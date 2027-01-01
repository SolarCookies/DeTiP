// diggablesurface_render, native: the garden ground drawn (docs/native_renderer.md 3.8, Round 5). The console's
// diggableSurfaceDraw (0x822F2150, docs/re/terrain_draw.md 7 to 9) set the device up and drew the ground's blocks for the
// pass it was called in: in the opaque pass (job 3) the long grass fins and patches, the ground colour, the ice, the
// perimeter meshes, the projected decal and the twelve grass shells; in the transparent pass (job 4) the water.
// diggableSurfaceDrawScreenMask (0x822F1278, section 5) drew the ground into the screen mask in job 6. Natively each
// makes a terrain record (render/terrain/terrain_work.h) of the same draws, with the same constants and textures, into
// the command buffer of the job's device.
//
// What a record needs beyond the instance: the ground's fields encoded as diggableSurfaceUploadFields encodes them, read
// from the instance's float grids (the console's field textures held the same bytes in its tiled layout); the long grass
// fin vertices of the fin buffer the game drew (game/render/render_resources.h); the garden setup's meshes, made once
// into the renderer's buffers and let go with the surface.
//
// Not drawn yet: the projected decal (D6), the reflection pass at the end of the screen mask job with its stencil prime,
// and the grass occluders of the screen mask's green channel (their models' pass 4); the sun shadow cascades are cleared
// but not drawn, so nothing is shadowed.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

#include "core/native.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/draw/draw.h"
#include "game/garden/garden_types.h"
#include "game/modding/packets/ground_drawing.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatabg/pinatabg_pending.h"
#include "game/avatar/avatar_types.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/render/render_resources.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "render/models/model_buffers.h"
#include "render/render_quality.h"
#include "render/renderer.h"
#include "render/terrain/terrain_work.h"

namespace detip::native::diggablesurface {

namespace {

namespace terrain = render::terrain;
using render::Sampling;
using render::Target;
using render::TextureRef;
using rendermanager::rendermanagerGlobalState_s;
using terrain::Binding;
using terrain::DrawKind;
using terrain::TerrainDraw;
using terrain::TerrainWork;

// The heights the field textures carry: clamped to this range and stored as (h + 31) / 72 in eight bits.
constexpr float kHeightMin = -31.0f;
constexpr float kHeightRange = 72.0f;

constexpr int32_t kGardenSetupUnit = 10;
constexpr uint32_t kPassOpaque = 1;
constexpr uint32_t kPassTransparent = 2;

// The fins', patches' and shells' alpha test, and the fins' and patches' alpha to mask (docs/re/terrain_draw.md 8).
constexpr float kAlphaReference = 2.0f / 255.0f;
constexpr uint32_t kAlphaToMaskOffsets = 0xAA;
constexpr int kShellLayers = 12;
constexpr size_t kDrawsExpected = 32;  // about a garden's draws in a pass, the shells most of them
constexpr float kWaterLevel = -3.0f;  // 0.05 * sin(0) - 3: the water quad's height (diggableSurfaceBuildWaterQuad)

// The draws' own constants (docs/re/terrain_draw.md 8 and 9).
constexpr float kShadowBias = 0.001f;
constexpr float kExtraLightScale = 0.65f;
constexpr float kPerimeterKillScale = 0.505f;
constexpr int32_t kScenePinarctic = 33;  // its long grass patches are tinted
constexpr int32_t kSceneTypeDriedTint = 4;
constexpr float kSixteenByNine = 16.0f / 9.0f;

// The garden setup's meshes in the shaders' vertex layouts (terrain_work.h MeshLayout): floats a vertex.
constexpr size_t kLongGrassFloats = sizeof(db::dbGardenLongGrassVertex_s) / sizeof(float);
constexpr size_t kLongGrassCopies = 4;  // the long grass quads address four copies of the vertices

void Set4(float out[4], float x, float y, float z, float w) {
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

void Copy3(float out[4], const ml::mlVec& v, float w) { Set4(out, v.x, v.y, v.z, w); }

// a * b in the game's row vector order.
ml::mlMtx44 Multiply(const ml::mlMtx44& a, const ml::mlMtx44& b) {
  ml::mlMtx44 out{};
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out.m[r][c] = a.m[r][0] * b.m[0][c] + a.m[r][1] * b.m[1][c] + a.m[r][2] * b.m[2][c] + a.m[r][3] * b.m[3][c];
    }
  }
  return out;
}

// The constant rows the game writes for a matrix (its transpose: register i is column i).
template <size_t Rows>
void StoreRows(float (&out)[Rows][4], const ml::mlMtx44& m) {
  for (size_t r = 0; r < Rows; ++r) {
    for (size_t c = 0; c < 4; ++c) {
      out[r][c] = m.m[c][r];
    }
  }
}

ml::mlMtx44 ViewProjection(const rendermanagerGlobalState_s& state) {
  return Multiply(state.matrices[rendermanager::kGlobalStateView], state.matrices[rendermanager::kGlobalStateProjection]);
}

// A texture of the surface as a draw binds it.
TextureRef Ref(const db::dbTexture_s* texture, const Sampling& sampling, uint32_t frame = 0) {
  if (texture == nullptr) {
    return {};
  }
  const uint32_t frames = std::max<uint32_t>(texture->numFrames, 1);
  return TextureRef{texture->renderTexture, static_cast<uint16_t>(frame % frames), sampling};
}

TextureRef& Texture(TerrainDraw& draw, Binding binding) { return draw.textures[uint32_t(binding)]; }

render::Renderer* RendererOf() { return render::renderDeviceRenderer(); }

// ---------------------------------------------------------------------------------------------------------------
// What the records share: the encoded fields, the fins, the garden setup's meshes

// The field textures' bytes from the instance's float grids, as diggableSurfaceUploadFields encodes them: eight bits,
// clamped and truncated, the height as (h + 31) / 72. Looked at once a tick, encoded only when the grids changed and
// compared with the last encoding, so the renderer uploads only what looks different.
class FieldEncoder {
 public:
  std::shared_ptr<const terrain::FieldImages> Encode(const diggablesurfaceInst_s* surface, uint32_t tick) {
    const std::lock_guard lock(mutex_);
    if (last_ && surface == surface_ && tick == tick_) {
      return last_;
    }
    surface_ = surface;
    tick_ = tick;
    if (last_ && std::memcmp(grids_.data(), &surface->field, grids_.size()) == 0) {
      return last_;
    }
    std::memcpy(grids_.data(), &surface->field, grids_.size());
    Fill(surface->field, scratch_);
    if (!last_ || scratch_.a != last_->a || scratch_.b != last_->b) {
      auto images = std::make_shared<terrain::FieldImages>(scratch_);
      images->serial = ++serial_;
      last_ = std::move(images);
    }
    return last_;
  }

 private:
  static uint8_t Unit(float value) { return static_cast<uint8_t>(std::clamp(value * 255.0f, 0.0f, 255.0f)); }

  static void Fill(const diggableSurfaceField_s& field, terrain::FieldImages& out) {
    for (uint32_t x = 0; x < terrain::kGridVertices; ++x) {
      for (uint32_t z = 0; z < terrain::kGridVertices; ++z) {
        const uint32_t vertex = x * terrain::kGridVertices + z;
        const float height = std::clamp(field.heightField[vertex], kHeightMin, kHeightMin + kHeightRange);
        uint8_t* a = &out.a[(z * terrain::kGridVertices + x) * 4];
        a[0] = Unit((height - kHeightMin) / kHeightRange);
        a[1] = Unit(field.driedGroundField[vertex]);
        a[2] = Unit(field.grassLengthField[vertex]);
        a[3] = Unit(field.mudField[vertex]);
        uint8_t* b = &out.b[(z * terrain::kGridVertices + x) * 4];
        b[0] = Unit(field.sandField[vertex]);
        b[1] = Unit(field.snowField[vertex]);
        b[2] = 0;
        b[3] = 0;
      }
    }
  }

  // The float grids Fill reads stand first in the fields, one after another.
  static constexpr size_t kGridBytes = offsetof(diggableSurfaceField_s, snowAreaField);

  std::mutex mutex_;
  std::array<uint8_t, kGridBytes> grids_{};  // the grids last encoded
  terrain::FieldImages scratch_;
  std::shared_ptr<const terrain::FieldImages> last_;
  const diggablesurfaceInst_s* surface_ = nullptr;
  uint32_t tick_ = 0;
  uint64_t serial_ = 0;
};

FieldEncoder& Fields() {
  static FieldEncoder* const encoder = new FieldEncoder();
  return *encoder;
}

// A DEC3N word's three signed normalised components, x in the low ten bits.
void DecodeDec3N(uint32_t word, float out[3]) {
  for (int i = 0; i < 3; ++i) {
    const int32_t v = static_cast<int32_t>(word << (22 - 10 * i)) >> 22;
    out[i] = std::max(static_cast<float>(v) / 511.0f, -1.0f);
  }
}

// The long grass fins of a fin vertex buffer in the shader's form, placed twice; converted when the buffer's contents
// change. The game writes a buffer again and again with what it holds, and draws from its two fin buffers in turn, so
// the contents last converted are kept too: a buffer that holds them takes their mesh, and nothing is uploaded.
class FinConverter {
 public:
  std::shared_ptr<const terrain::FinMesh> Convert(const gpu::D3DVertexBuffer* buffer) {
    constexpr size_t kVertices = size_t(terrain::kGridVertices) * terrain::kGridVertices;
    if (buffer == nullptr || buffer->serial == 0 || buffer->bytes.size() < kVertices * sizeof(diggablesurfaceFinVertex_s)) {
      return nullptr;
    }
    const std::lock_guard lock(mutex_);
    Entry& entry = entries_[buffer];
    if (entry.mesh && entry.serial == buffer->serial) {
      return entry.mesh;
    }
    const std::span<const uint8_t> contents(buffer->bytes.data(), kVertices * sizeof(diggablesurfaceFinVertex_s));
    if (last_ && std::ranges::equal(contents, contents_)) {
      entry = {buffer->serial, last_};
      return entry.mesh;
    }
    contents_.assign(contents.begin(), contents.end());
    auto mesh = std::make_shared<terrain::FinMesh>();
    mesh->vertices.resize(kVertices * 2);
    const auto* source = reinterpret_cast<const diggablesurfaceFinVertex_s*>(buffer->bytes.data());
    for (size_t v = 0; v < kVertices; ++v) {
      const diggablesurfaceFinVertex_s& in = source[v];
      terrain::FinVertex& out = mesh->vertices[v];
      Set3(out.position, in.position);
      DecodeDec3N(in.normal, out.normal);
      // The UBYTE4N element as the console's fetch reads it, x from the word's last byte.
      out.texcoord0[0] = in.brightness;
      out.texcoord0[1] = in.unknown_12;
      out.texcoord0[2] = in.longGrass;
      out.texcoord0[3] = in.dried;
      out.texcoord1[0] = 0.0f;  // the float16 coordinates no fin shader reads
      out.texcoord1[1] = 0.0f;
      mesh->vertices[kVertices + v] = out;
    }
    mesh->serial = ++serial_;
    last_ = std::move(mesh);
    entry = {buffer->serial, last_};
    return entry.mesh;
  }

  void Forget(const gpu::D3DVertexBuffer* buffer) {
    const std::lock_guard lock(mutex_);
    entries_.erase(buffer);
  }

 private:
  static void Set3(float out[3], const ml::mlVec& v) {
    out[0] = v.x;
    out[1] = v.y;
    out[2] = v.z;
  }

  struct Entry {
    uint64_t serial = 0;
    std::shared_ptr<const terrain::FinMesh> mesh;
  };

  std::mutex mutex_;
  std::map<const gpu::D3DVertexBuffer*, Entry> entries_;
  std::vector<uint8_t> contents_;                // what the last mesh was converted from
  std::shared_ptr<const terrain::FinMesh> last_;
  uint64_t serial_ = 0;
};

FinConverter& Fins() {
  static FinConverter* const converter = new FinConverter();
  return *converter;
}

template <typename T>
std::vector<uint8_t> BytesOf(const T* values, size_t count) {
  const auto* bytes = reinterpret_cast<const uint8_t*>(values);
  return std::vector<uint8_t>(bytes, bytes + count * sizeof(T));
}

// The garden setup's meshes and the water quad in the renderer's buffers, made at their first draw and let go with the
// surface (diggableSurfaceRenderRelease).
class MeshBuffers {
 public:
  terrain::TerrainMesh Get(const diggablesurfaceInst_s* surface, const db::dbGardenMesh_s& mesh, terrain::MeshLayout layout) {
    const std::lock_guard lock(mutex_);
    return Made(surface, mesh, layout).mesh;
  }

  // A perimeter mesh as its grass shells draw it: its vertices, with only the triangles a shell can show. A shell
  // vertex whose grass weight (texCoord1) is 0 is killed (TerrainPerimeterShellVS), and the console removes a triangle
  // whose three vertices are all killed before it is drawn (docs/re/terrain_draw.md 8.7), so those triangles are left
  // out here rather than drawn and discarded pixel by pixel. No index list when no triangle has grass.
  terrain::TerrainMesh GetShells(const diggablesurfaceInst_s* surface, const db::dbGardenMesh_s& mesh) {
    const std::lock_guard lock(mutex_);
    const Mesh& made = Made(surface, mesh, terrain::MeshLayout::kPerimeter);
    return {made.mesh.vertices, made.shellIndices, made.shellIndexCount};
  }

  // The water quad of draw W1 for the garden's width: diggableSurfaceBuildWaterQuad's four corners, a quad list.
  terrain::TerrainMesh WaterQuad(const diggablesurfaceInst_s* surface, float width) {
    const std::lock_guard lock(mutex_);
    terrain::TerrainMesh& made = meshes_[{surface, nullptr}].mesh;
    if (!made.vertices) {
      const float h = width * 0.5f;
      const float corners[] = {h, kWaterLevel, -h, -h, kWaterLevel, -h, -h, kWaterLevel, h, h, kWaterLevel, h};
      const uint32_t indices[] = {0, 1, 2, 0, 2, 3};
      made = Upload(BytesOf(corners, std::size(corners)), BytesOf(indices, std::size(indices)), uint32_t(std::size(indices)));
    }
    return made;
  }

  void Release(const diggablesurfaceInst_s* surface) {
    render::Renderer* const renderer = RendererOf();
    const std::lock_guard lock(mutex_);
    for (auto it = meshes_.begin(); it != meshes_.end();) {
      if (it->first.first != surface) {
        ++it;
        continue;
      }
      if (renderer != nullptr) {
        renderer->buffers().Release(it->second.mesh.vertices);
        renderer->buffers().Release(it->second.mesh.indices);
        renderer->buffers().Release(it->second.shellIndices);
      }
      it = meshes_.erase(it);
    }
  }

 private:
  // A mesh and, for a perimeter mesh, its shells' index list (GetShells).
  struct Mesh {
    terrain::TerrainMesh mesh;
    render::BufferId shellIndices;
    uint32_t shellIndexCount = 0;
  };

  Mesh& Made(const diggablesurfaceInst_s* surface, const db::dbGardenMesh_s& mesh, terrain::MeshLayout layout) {
    Mesh& made = meshes_[{surface, &mesh}];
    if (!made.mesh.vertices && mesh.vertices != nullptr && mesh.indices != nullptr && mesh.numVertices > 0 && mesh.numIndices > 0) {
      made.mesh = Make(mesh, layout);
      if (layout == terrain::MeshLayout::kPerimeter && made.mesh.vertices) {
        MakeShellIndices(mesh, made);
      }
    }
    return made;
  }

  // The triangles of a perimeter mesh with a vertex whose grass weight is not 0, as Make lists them.
  static void MakeShellIndices(const db::dbGardenMesh_s& mesh, Mesh& made) {
    const auto* vertices = static_cast<const db::dbGardenPerimeterVertex_s*>(mesh.vertices.get());
    const auto count = static_cast<uint32_t>(mesh.numVertices);
    const uint32_t* indices = mesh.indices.get();
    std::vector<uint32_t> list;
    for (int32_t i = 0; i + 3 <= mesh.numIndices; i += 3) {
      const uint32_t* t = indices + i;
      if (std::max({t[0], t[1], t[2]}) >= count) {
        continue;
      }
      if (vertices[t[0]].texCoord1 != 0.0f || vertices[t[1]].texCoord1 != 0.0f || vertices[t[2]].texCoord1 != 0.0f) {
        list.insert(list.end(), {t[0], t[1], t[2]});
      }
    }
    render::Renderer* const renderer = RendererOf();
    if (list.empty() || renderer == nullptr) {
      return;
    }
    made.shellIndexCount = static_cast<uint32_t>(list.size());
    made.shellIndices = renderer->buffers().Create(BytesOf(list.data(), list.size()), render::models::BufferUse::kIndex, "terrain perimeter shell indices");
  }

  static terrain::TerrainMesh Upload(std::vector<uint8_t> vertices, std::vector<uint8_t> indices, uint32_t count) {
    render::Renderer* const renderer = RendererOf();
    if (renderer == nullptr) {
      return {};
    }
    return {renderer->buffers().Create(std::move(vertices), render::models::BufferUse::kVertex, "terrain mesh"), renderer->buffers().Create(std::move(indices), render::models::BufferUse::kIndex, "terrain mesh indices"), count};
  }

  // A mesh's vertices as they are (the long grass's four times in a row) and its indices as a triangle list: the long
  // grass quads (corner * n + vertex) split into two triangles each.
  static terrain::TerrainMesh Make(const db::dbGardenMesh_s& mesh, terrain::MeshLayout layout) {
    const size_t count = static_cast<size_t>(mesh.numVertices);
    const auto* indices = mesh.indices.get();
    std::vector<uint32_t> list;
    std::vector<uint8_t> vertices;
    switch (layout) {
      case terrain::MeshLayout::kLongGrass: {
        const auto* first = static_cast<const db::dbGardenLongGrassVertex_s*>(mesh.vertices.get());
        for (size_t copy = 0; copy < kLongGrassCopies; ++copy) {
          const std::vector<uint8_t> bytes = BytesOf(first, count);
          vertices.insert(vertices.end(), bytes.begin(), bytes.end());
        }
        for (int32_t i = 0; i + 4 <= mesh.numIndices; i += 4) {
          const uint32_t* q = indices + i;
          if (std::max({q[0], q[1], q[2], q[3]}) < count * kLongGrassCopies) {
            list.insert(list.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
          }
        }
        static_assert(kLongGrassFloats == 12);
        break;
      }
      case terrain::MeshLayout::kPerimeter: vertices = BytesOf(static_cast<const db::dbGardenPerimeterVertex_s*>(mesh.vertices.get()), count); break;
      case terrain::MeshLayout::kWater: vertices = BytesOf(static_cast<const db::dbGardenWaterVertex_s*>(mesh.vertices.get()), count); break;
    }
    if (layout != terrain::MeshLayout::kLongGrass) {
      for (int32_t i = 0; i + 3 <= mesh.numIndices; i += 3) {
        const uint32_t* t = indices + i;
        if (std::max({t[0], t[1], t[2]}) < count) {
          list.insert(list.end(), {t[0], t[1], t[2]});
        }
      }
    }
    if (list.empty()) {
      return {};
    }
    const uint32_t indexCount = static_cast<uint32_t>(list.size());
    return Upload(std::move(vertices), BytesOf(list.data(), list.size()), indexCount);
  }

  std::mutex mutex_;
  std::map<std::pair<const diggablesurfaceInst_s*, const db::dbGardenMesh_s*>, Mesh> meshes_;
};

MeshBuffers& Meshes() {
  static MeshBuffers* const meshes = new MeshBuffers();
  return *meshes;
}

// The garden setup of the background's model, null without one.
const db::dbGardenSetup_s* SetupOf(const avatar::avatarInst_s* background) {
  const db::dbModel_s* const model = background != nullptr ? background->_model.model.get() : nullptr;
  return model != nullptr ? static_cast<const db::dbGardenSetup_s*>(db::meGetUnit(model, kGardenSetupUnit)) : nullptr;
}

// The meshes of a list the main camera sees (meIsBoxInMainCameraFrustum, as the console tests them), with their places.
template <typename Each>
void ForEachMesh(const db::dbGardenMesh_s* meshes, int32_t count, bool cull, Each&& each) {
  for (int32_t i = 0; meshes != nullptr && i < count; ++i) {
    ml::mlVec min = meshes[i].min;
    ml::mlVec max = meshes[i].max;
    if (!cull || support::meIsBoxInMainCameraFrustum(&min, &max) != 0) {
      each(static_cast<uint32_t>(i), meshes[i]);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------
// The draws' constants and textures (docs/re/terrain_draw.md 4 to 9)

// What every draw shares: the camera, the light, the field decoding and the scene's tone curve (PS b132, which the
// terrain code never sets: the models' value, the scene's screen mask flag).
TerrainDraw BaseDraw(DrawKind kind, const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state) {
  TerrainDraw draw;
  draw.kind = kind;
  terrain::TerrainConstants& c = draw.constants;
  StoreRows(c.view_projection, ViewProjection(state));
  Set4(c.height_decode, kHeightRange, -kHeightMin, surface->width * 0.5f - 1.0f, 1.0f / surface->width);
  Copy3(c.camera_position, state.cameraPosition, 0.0f);
  Set4(c.ambient, state.ambient.x, state.ambient.y, state.ambient.z, state.ambient.w);
  Copy3(c.sun_direction, state.sunDirection, 0.0f);
  Set4(c.sun_colour, state.sunColour.x, state.sunColour.y, state.sunColour.z, state.sunColour.w);
  c.flags[0] = state.screenMaskValid != 0 ? terrain::kFlagToneMap : 0;
  return draw;
}

// The sun shadow cascades: world to map UV (rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx) and the depth row
// of each, its w lowered by the draw's bias.
void FillShadows(TerrainDraw& draw, const rendermanagerGlobalState_s& state, float bias) {
  terrain::TerrainConstants& c = draw.constants;
  for (uint32_t cascade = 0; cascade < 2; ++cascade) {
    ml::mlMtx44 toUv;
    rendermanager::rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx(&state, cascade, &toUv);
    StoreRows(c.shadow_uv[cascade], toUv);
    const ml::mlMtx44 light = Multiply(state.matrices[6 + cascade], state.matrices[8 + cascade]);
    for (int r = 0; r < 4; ++r) {
      c.shadow_depth[cascade][r] = light.m[r][2];
    }
    c.shadow_depth[cascade][3] -= bias;
  }
  Texture(draw, Binding::kShadowMap0) = render::TargetRef(Target::kSunShadow0, render::kShadowMap);
  Texture(draw, Binding::kShadowMap1) = render::TargetRef(Target::kSunShadow1, render::kShadowMap);
}

// The view projection to screen mask coordinates, (0.5 (x + w), 0.5 (w - y), w) (render_SetScreenProjConstants), and the
// half pixel the ground's PS c10 adds.
void FillScreenProjection(terrain::TerrainConstants& c, const rendermanagerGlobalState_s& state) {
  ml::mlMtx44 toScreen{};
  toScreen.m[0][0] = 0.5f;
  toScreen.m[1][1] = -0.5f;
  toScreen.m[3][0] = 0.5f;
  toScreen.m[3][1] = 0.5f;
  toScreen.m[3][2] = 1.0f;
  toScreen.m[3][3] = 1.0f;
  StoreRows(c.screen_projection, Multiply(ViewProjection(state), toScreen));
  const video::videoParams_s* const params = video::videoMainGetParams();
  Set4(c.screen_offset, 0.5f / static_cast<float>(params->width), 0.5f / static_cast<float>(params->height), 0.0f, 0.0f);
}

// The second light: the sun mirrored in XZ (ground PS c33, water PS c25).
void FillExtraDirection(terrain::TerrainConstants& c) {
  const float* sun = c.sun_direction;
  const float length = std::sqrt(sun[0] * sun[0] + sun[1] * sun[1] + sun[2] * sun[2]);
  const float inverse = length > 0.0f ? 1.0f / length : 0.0f;
  Set4(c.extra_direction, -sun[0] * inverse, sun[1] * inverse, -sun[2] * inverse, 0.0f);
}

float SceneTime(const diggablesurfaceInst_s* surface) {
  const app::appScene_s* const scene = SceneOf(surface);
  return scene != nullptr ? scene->timer.elapsedSecs : 0.0f;
}

// The ground colour's constants and textures (D3, docs/re/terrain_draw.md 8.3), which the perimeter colour shares.
TerrainDraw GroundDraw(DrawKind kind, const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state, int32_t sceneType) {
  TerrainDraw draw = BaseDraw(kind, surface, state);
  terrain::TerrainConstants& c = draw.constants;
  FillScreenProjection(c, state);
  FillExtraDirection(c);
  // The extra directional light, weaker as the sun climbs.
  const float extra = kExtraLightScale * (1.0f - std::fabs(state.sunDirection.y));
  Set4(c.extra_colour, extra * state.skyAmbient.x, extra * state.skyAmbient.y, extra * state.skyAmbient.z, state.skyAmbient.w);
  if (sceneType == kSceneTypeDriedTint) {
    Set4(c.dried_tint, surface->driedTint[0] / 255.0f, surface->driedTint[1] / 255.0f, surface->driedTint[2] / 255.0f, 1.0f);
  }
  // The white boundary line (PS c251, c254).
  const float v0 = surface->waterLevels[0], v1 = surface->waterLevels[1], v2 = surface->waterLevels[2];
  Set4(c.white_line_filter, v1, v0 - v1, 0.015f / v2, 0.0005f);
  const float distance = surface->whiteLineDistanceFromCentre, thickness = surface->whiteLineThickness;
  Set4(c.white_line, -distance, thickness + distance, 0.3f, 0.5f * thickness);

  Sampling mask = render::kLinearClamp;
  mask.mag = render::Filter::kPoint;
  Texture(draw, Binding::kSoilDiffuse) = Ref(surface->floorTexture, render::kLinearWrap);
  Texture(draw, Binding::kDepthRamp) = Ref(surface->layerTexture, render::kLinearWrap);
  Texture(draw, Binding::kGrassColour) = Ref(surface->grassTexture, render::kLinearWrap);
  Texture(draw, Binding::kSoilNormal) = Ref(surface->normalMapTexture, render::kLinearWrap);
  Texture(draw, Binding::kScreenMask) = render::TargetRef(Target::kScreenMask, mask);
  Texture(draw, Binding::kParallaxHeight) = Ref(surface->heightMapTexture, render::kPointWrap);
  Texture(draw, Binding::kOcclusion) = Ref(surface->occMapTexture, render::kMipPoint);
  Texture(draw, Binding::kSandDiffuse) = Ref(surface->sandTexture, render::kMipPoint);
  Texture(draw, Binding::kSandNormal) = Ref(surface->sandNormalMapTexture, render::kMipPoint);
  Texture(draw, Binding::kSnowDiffuse) = Ref(surface->snowTexture, render::kMipPoint);
  Texture(draw, Binding::kSnowNormal) = Ref(surface->snowNormalMapTexture, render::kMipPoint);
  return draw;
}

// D4: the ice overlay, from the ice parameters the garden's setup loaded.
TerrainDraw IceDraw(const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state) {
  TerrainDraw draw = BaseDraw(DrawKind::kIce, surface, state);
  terrain::TerrainConstants& c = draw.constants;
  FillScreenProjection(c, state);
  const float* a = surface->iceParamsA;
  const float* b = surface->iceParamsB;
  const float* cc = surface->iceParamsC;
  Set4(c.ice_edge, 0.9f, 9.999998f, 1.0f / (surface->width * 0.5f), 0.0f);
  Set4(c.ice_absorption, a[0], a[1], cc[0], cc[1]);
  Set4(c.ice_refraction, b[4], -b[5], b[4] - b[5], 1.0f / b[6]);
  Set4(c.ice_tiling, b[0], b[2], b[3], b[1]);
  Set4(c.ice_colour, surface->iceColour[0] / 255.0f, surface->iceColour[1] / 255.0f, surface->iceColour[2] / 255.0f, 1.0f / (b[6] * b[6]));
  Texture(draw, Binding::kIceEarth) = Ref(surface->iceEarthTexture, render::kLinearWrap);
  Texture(draw, Binding::kIceNormal) = Ref(surface->normalMapTexture, render::kLinearWrap);
  Texture(draw, Binding::kIceHeight) = Ref(surface->iceEarthHeightMap, render::kLinearWrap);
  Texture(draw, Binding::kIceAlpha) = Ref(surface->snowIceAlpha, render::kLinearWrap);
  draw.field_b_wraps = true;  // the ice resets s7 to wrap
  return draw;
}

// The fins' and the patches' shared state (D1, D2): the shadows with the 0.001 bias, the wind, the alpha test and alpha
// to mask.
TerrainDraw GrassDraw(DrawKind kind, const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state) {
  TerrainDraw draw = BaseDraw(kind, surface, state);
  terrain::TerrainConstants& c = draw.constants;
  FillShadows(draw, state, kShadowBias);
  Set4(c.wind, SceneTime(surface), 0.0f, 0.0f, 0.0f);
  Set4(c.fin_grid, float(terrain::kGridVertices * terrain::kGridVertices), 0.0f, 0.0f, 1.0f / surface->width);
  Set4(c.alpha_test, kAlphaReference, 0.0f, 0.0f, 0.0f);
  c.flags[0] |= terrain::kFlagAlphaTest | terrain::kFlagAlphaToMask;
  c.flags[1] = kAlphaToMaskOffsets;
  Sampling finAlpha;
  finAlpha.v = render::Address::kClampToEdge;
  Texture(draw, Binding::kFinAlpha) = Ref(surface->longGrassTexture, finAlpha);
  Texture(draw, Binding::kGrassColour) = Ref(surface->grassTexture, render::kLinearWrap);
  return draw;
}

// D2: the long grass patch meshes, each with its own texture.
void AddPatches(TerrainWork& work, const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state, const db::dbGardenSetup_s& setup, int32_t sceneType) {
  const TerrainDraw base = GrassDraw(DrawKind::kPatches, surface, state);
  ForEachMesh(setup.patchMeshes.get(), setup.patchCount, true, [&](uint32_t i, const db::dbGardenMesh_s& mesh) {
    TerrainDraw draw = base;
    draw.mesh = Meshes().Get(surface, mesh, terrain::MeshLayout::kLongGrass);
    const float n = static_cast<float>(mesh.numVertices);
    Set4(draw.constants.patch_corners, 0.0f, n > 0.0f ? 1.0f / n : 0.0f, n, 1e-5f);
    Set4(draw.constants.patch_tint, sceneType == kScenePinarctic ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
    Texture(draw, Binding::kPatchTexture) = Ref(i < kPatches ? surface->patchTextures[i].get() : nullptr, render::kLinearWrap);
    work.draws.push_back(std::move(draw));
  });
}

// D5: the perimeter meshes' colour, each with its texture set (the ground's where the set leaves one out).
void AddPerimeter(TerrainWork& work, const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state, const db::dbGardenSetup_s& setup, int32_t sceneType) {
  TerrainDraw base = GroundDraw(DrawKind::kPerimeter, surface, state, sceneType);
  Set4(base.constants.perimeter_kill, kPerimeterKillScale * surface->width, 0.0f, 0.0f, 0.0f);
  ForEachMesh(setup.perimeterMeshes.get(), setup.perimeterCount, true, [&](uint32_t i, const db::dbGardenMesh_s& mesh) {
    TerrainDraw draw = base;
    draw.mesh = Meshes().Get(surface, mesh, terrain::MeshLayout::kPerimeter);
    const diggablesurfacePerimeterSet_s* set = i < kPerimeterSets ? &surface->perimeterSets[i] : nullptr;
    const auto pick = [](const db::dbTexture_s* own, const db::dbTexture_s* ground) { return own != nullptr ? own : ground; };
    Texture(draw, Binding::kPerimeterColour) = Ref(pick(set ? set->colour.get() : nullptr, surface->floorTexture), render::kMipPoint);
    Texture(draw, Binding::kPerimeterNormal) = Ref(pick(set ? set->normalMap.get() : nullptr, surface->normalMapTexture), render::kMipPoint);
    Texture(draw, Binding::kPerimeterOcclusion) = Ref(pick(set ? set->occlusionMap.get() : nullptr, surface->occMapTexture), render::kMipPoint);
    Texture(draw, Binding::kPerimeterHeight) = Ref(pick(set ? set->heightMap.get() : nullptr, surface->heightMapTexture), render::kMipPoint);
    work.draws.push_back(std::move(draw));
  });
}

// D7: the twelve grass shell layers, each the ground's then the perimeter meshes', bottom layer first.
void AddShells(TerrainWork& work, const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state, const db::dbGardenSetup_s* setup) {
  TerrainDraw base = BaseDraw(DrawKind::kShell, surface, state);
  terrain::TerrainConstants& c = base.constants;
  FillScreenProjection(c, state);
  Set4(c.shell_wind, 1.5f * state.sceneSecs, 0.06f, 0.0f, 0.0f);
  Set4(c.alpha_test, kAlphaReference, 0.0f, 0.0f, 0.0f);
  c.flags[0] |= terrain::kFlagAlphaTest;
  Texture(base, Binding::kGrassColour) = Ref(surface->grassTexture, render::kLinearWrap);
  Texture(base, Binding::kScreenMask) = render::TargetRef(Target::kScreenMask, render::kLinearClamp);
  const TextureRef grassTip = Ref(surface->grassTipTexture, render::kLinearWrap);
  TextureRef tip = grassTip;  // s3 keeps the last perimeter colour texture when a record has none
  for (int layer = 0; layer < kShellLayers; ++layer) {
    if (!render::quality::GrassLayerDrawn(layer)) {
      continue;
    }
    TerrainDraw shell = base;
    shell.kind = layer == 0 ? DrawKind::kShellBase : DrawKind::kShell;
    Set4(shell.constants.shell_layer, 0.0f, 0.08f * float(layer + 1), float(layer * layer) * 0.0044444f * 0.0006f, float(layer) / 15.0f);
    Texture(shell, Binding::kShellFur) = Ref(surface->grassFurTexture, render::kLinearWrap, static_cast<uint32_t>(layer));
    Texture(shell, Binding::kShellTip) = grassTip;
    TerrainDraw perimeter = shell;
    work.draws.push_back(std::move(shell));
    if (setup == nullptr) {
      continue;
    }
    perimeter.kind = layer == 0 ? DrawKind::kPerimeterShellBase : DrawKind::kPerimeterShell;
    Set4(perimeter.constants.shell_perimeter_mix, float(layer) * 0.0363636f, 0.0f, 0.0f, 0.0f);
    ForEachMesh(setup->perimeterMeshes.get(), setup->perimeterCount, true, [&](uint32_t i, const db::dbGardenMesh_s& mesh) {
      if (const db::dbTexture_s* colour = i < kPerimeterSets ? surface->perimeterSets[i].colour.get() : nullptr) {
        tip = Ref(colour, render::kLinearWrap);
      }
      TerrainDraw draw = perimeter;
      Texture(draw, Binding::kShellTip) = tip;
      draw.mesh = Meshes().GetShells(surface, mesh);
      if (draw.mesh.index_count != 0) {
        work.draws.push_back(std::move(draw));
      }
    });
  }
}

// W1, W2: the water quad and the water meshes (docs/re/terrain_draw.md 9).
void AddWater(TerrainWork& work, const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state, const db::dbGardenSetup_s* setup) {
  TerrainDraw base = BaseDraw(DrawKind::kWater, surface, state);
  terrain::TerrainConstants& c = base.constants;
  FillScreenProjection(c, state);
  FillExtraDirection(c);
  const float time = SceneTime(surface);
  Set4(c.water_scroll, std::fmod(0.0028f * time, 1.0f), std::fmod(0.0048f * time, 1.0f), std::fmod(-0.00088f * time, 1.0f), std::fmod(-0.001f * time, 1.0f));
  const float* p = surface->waterParams;
  Set4(c.water_specular, p[0], p[1], 1.0f / p[2], 1.0f / (1.0f - p[0]));
  // PS c27 (diggableSurfaceSetWaterAspectConstant): the scene copy's V scale for screens wider than 16:9. At exactly
  // 16:9 the console leaves the register as it was; the last value written stands in for it.
  static float aspectRows[2] = {1.0f, 0.0f};
  if (video::videoMainGetWorkspace()->wideScreen != 0 || state.aspect < kSixteenByNine) {
    aspectRows[0] = 1.0f;
    aspectRows[1] = 0.0f;
  } else if (state.aspect > kSixteenByNine) {
    aspectRows[0] = 0.75f;
    aspectRows[1] = 0.175f;
  }
  Set4(c.water_aspect, aspectRows[0], aspectRows[1], 0.0f, 0.0f);
  Texture(base, Binding::kWaterBump0) = Ref(surface->waterBumpTexture1, render::kLinearWrap);
  Texture(base, Binding::kWaterBump1) = Ref(surface->waterBumpTexture2, render::kLinearWrap);
  Texture(base, Binding::kSceneColour) = render::TargetRef(Target::kSceneColourCopy, render::kLinearClamp);
  Texture(base, Binding::kSceneColourPoint) = render::TargetRef(Target::kSceneColourCopy, render::kPointClamp);
  Texture(base, Binding::kEnvironmentCube) = render::TextureRef{support::supportGenCubeMapGetTexture(), 0, render::kLinearWrap};
  Texture(base, Binding::kReflection) = render::TargetRef(Target::kReflection, render::kPointClamp);
  Texture(base, Binding::kSceneDepth) = render::TargetRef(Target::kSceneDepth, render::kPointWrap);
  // The reflected models are traced in screen space: natively nothing draws them into the reflection target.
  c.flags[0] |= terrain::kFlagScreenSpaceReflection;

  TerrainDraw quad = base;
  quad.mesh = Meshes().WaterQuad(surface, surface->width);
  work.draws.push_back(std::move(quad));
  if (setup == nullptr) {
    return;
  }
  ForEachMesh(setup->waterMeshes.get(), setup->waterCount, true, [&](uint32_t, const db::dbGardenMesh_s& mesh) {
    TerrainDraw draw = base;
    draw.mesh = Meshes().Get(surface, mesh, terrain::MeshLayout::kWater);
    work.draws.push_back(std::move(draw));
  });
}

std::shared_ptr<TerrainWork> NewWork(const diggablesurfaceInst_s* surface, const rendermanagerGlobalState_s& state) {
  auto work = std::make_shared<TerrainWork>();
  work->width = surface->width;
  work->fields = Fields().Encode(surface, state.tick);
  work->draws.reserve(kDrawsExpected);
  return work;
}

}  // namespace

// diggableSurfaceDraw(surface, background, pass, a, device, view): the ground's blocks of the pass as one record into
// the job's command buffer. Pass bit 0, in the game's order: the long grass fins (D1), the patches (D2), the ground
// colour (D3), the ice where the garden has it (D4), the perimeter meshes (D5) and the grass shells (D7). Pass bit 1:
// the water (W1, W2). The view is the job's captured state.
void diggableSurfaceDraw(diggablesurfaceInst_s* surface, avatar::avatarInst_s* background, uint32_t pass, [[maybe_unused]] uint32_t a, gpu::D3DDevice* device, const scene::sceneObjDrawView_s* view) {
  if ((pass & (kPassOpaque | kPassTransparent)) == 0 || view == nullptr || device == nullptr) {
    return;
  }
  const auto& state = *reinterpret_cast<const rendermanagerGlobalState_s*>(view);
  const db::dbGardenSetup_s* const setup = SetupOf(background);
  std::shared_ptr<TerrainWork> work = NewWork(surface, state);
  if ((pass & kPassOpaque) != 0) {
    work->surfaces = modding::packets::GroundSurfacesOf(surface, state.tick);  // native only: null for the game's own ground
    const int32_t sceneType = app::TrapAreaLike(app::appSceneGetDrawnSceneId());
    TerrainDraw fins = GrassDraw(DrawKind::kFins, surface, state);
    work->fins = Fins().Convert(surface->finVertexBuffers[surface->finIndex & 1]);
    if (work->fins) {
      work->draws.push_back(std::move(fins));
    }
    if (setup != nullptr) {
      AddPatches(*work, surface, state, *setup, sceneType);
    }
    TerrainDraw ground = GroundDraw(DrawKind::kGround, surface, state, sceneType);
    ground.constants.flags[0] |= terrain::kFlagWhiteLine;  // PS b128 is set for the ground draw only
    work->draws.push_back(std::move(ground));
    if (surface->iceEnable != 0) {
      work->draws.push_back(IceDraw(surface, state));
    }
    if (setup != nullptr) {
      AddPerimeter(*work, surface, state, *setup, sceneType);
    }
    AddShells(*work, surface, state, setup);
  }
  if ((pass & kPassTransparent) != 0) {
    AddWater(*work, surface, state, setup);
  }
  render::renderCommandBufferAdd(device, std::move(work));
}
DETIP_NATIVE(sub_822F2150, diggableSurfaceDraw);

// diggableSurfaceDrawScreenMask(surface, scene, device, state): the ground (M1) and the perimeter meshes (M2) into the
// screen mask, red the sun shadow, blue the grass, alpha the dried ground (docs/re/terrain_draw.md 5). The console drew
// into the mask's own surface with GREATER_EQUAL on its reversed depth; the frame script's kScreenMask pass is that.
void diggableSurfaceDrawScreenMask(diggablesurfaceInst_s* surface, app::appScene_s* scene, gpu::D3DDevice* device, const rendermanagerGlobalState_s* state) {
  if (surface == nullptr || state == nullptr) {
    return;
  }
  std::shared_ptr<TerrainWork> work = NewWork(surface, *state);
  TerrainDraw ground = BaseDraw(DrawKind::kScreenMask, surface, *state);
  FillShadows(ground, *state, 0.0f);
  // PS c255: at night the shadow fades out within a radius around the cursor (70 times the float at 0x82BF2D08, the
  // screen's desaturation amount); by day the radius is 0 (no fade). Both are the job's captured ones.
  constexpr float kNightRadius = 70.0f;
  const bool day = state->dayFraction > 0.25f && state->dayFraction < 0.75f;
  Copy3(ground.constants.shadow_fade, state->cursorPosition, day ? 0.0f : kNightRadius * state->darknessTint[1].x);
  TerrainDraw perimeter = ground;
  perimeter.kind = DrawKind::kPerimeterMask;
  work->draws.push_back(std::move(ground));
  if (const db::dbGardenSetup_s* setup = SetupOf(app::appSceneGetFirstBackground(scene)); setup != nullptr) {
    ForEachMesh(setup->perimeterMeshes.get(), setup->perimeterCount, true, [&](uint32_t, const db::dbGardenMesh_s& mesh) {
      TerrainDraw draw = perimeter;
      draw.mesh = Meshes().Get(surface, mesh, terrain::MeshLayout::kPerimeter);
      work->draws.push_back(std::move(draw));
    });
  }
  render::renderCommandBufferAdd(device, std::move(work));
}
DETIP_NATIVE(sub_822F1278, diggableSurfaceDrawScreenMask);

diggablesurfaceInst_s* diggableSurfaceOfScene(app::appScene_s* scene) {
  constexpr uint32_t kDefIdPinataBg = 23;
  const scene::sceneMainPinataWorkspace_s* const pinata = scene != nullptr ? scene->game.get() : nullptr;
  const garden::gardenMain_s* const garden = pinata != nullptr ? pinata->garden.get() : nullptr;
  avatar::avatarInst_s* const background = garden != nullptr ? app::appSceneGetFirstBackground(garden->scene) : nullptr;
  if (background == nullptr || background->objectInstance.defId != kDefIdPinataBg) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The surface's draw data let go when it is destroyed: its meshes in the renderer's buffers and its fins' conversions.
void diggableSurfaceRenderRelease(const diggablesurfaceInst_s* surface) {
  Meshes().Release(surface);
  Fins().Forget(surface->finVertexBuffers[0]);
  Fins().Forget(surface->finVertexBuffers[1]);
}

}  // namespace detip::native::diggablesurface

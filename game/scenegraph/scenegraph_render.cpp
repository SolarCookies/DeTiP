// scenegraph_render, native: a model instance drawn into a pass (scenegraphDrawRender, 0x822734A8): the native
// meLinearRender of docs/native_renderer.md 3.5, after the old game's walker (native/scene/native_models.cpp). The
// walk goes down the model's draw nodes as the console's did, the pass mask and the instance's enabled nodes pruning
// subtrees, each node setting the state the geometry under it draws with; every geometry node becomes a draw of one
// ModelWork (render/models/model_work.h), added to the command buffer the device records into.
//
// The model's GPU meshes are made here at their first draw, from the CPU vertices and index lists the model loader
// keeps in the nodes, and let go when the model's nodes are released (the node function table's release).
//
// Drawn plainly (docs/native_renderer.md 9, Round 6): tessellated and user pointer geometry take the model's own
// vertices. Fur shells stand between each skinned root and the tip the fur physics prepass simulated this tick
// (scenegraphDrawFurPhysicsPrepass below, render/models/model_fur_physics.h), or along the normals when it did not run
// (on a device without compute, the OpenGL 3.3 tier, it never does).

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/app/app_scene.h"
#include "game/app/app_ticker.h"
#include "game/db/db_types.h"
#include "game/gl/gl_model_pending.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/prim/prim.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/render/render_resources.h"
#include "game/rendermanager/rendermanager.h"
#include "game/rendermanager/rendermanager_cursor_light.h"
#include "game/scene/scene_access.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_draw_nodes.h"
#include "ml/ml_vec_ops.h"
#include "render/models/model_buffers.h"
#include "render/models/model_coats.h"
#include "render/models/model_fur_physics.h"
#include "render/models/model_materials.h"
#include "render/models/model_vertex.h"
#include "render/models/model_work.h"
#include "render/render_quality.h"
#include "render/renderer.h"

namespace detip::native::scenegraph {

namespace {

namespace models = render::models;

// ndGeometry_s.flags.
constexpr uint32_t kGeometryDoubleSided = 0x1;
// Native, of a mod's own model (docs/native_fabric_models.md): of the translucent draws marked with it the farthest is first,
// so that one wing is seen through the other. No model of the game's has it.
constexpr uint32_t kGeometryFarFirst = 0x100;

// dbScenegraph_s.flags: the model is lit by the models' own ambient colour.
constexpr uint32_t kScenegraphFlagModelAmbient = 0x2;

// The index a strip starts again at.
constexpr uint16_t kStripRestart = 0xFFFF;

// ndShaderParamsLayer_s.flags: the coordinates wrap rather than clamp.
constexpr uint16_t kLayerWrapU = 0x1;
constexpr uint16_t kLayerWrapV = 0x2;

// ndShaderParams_s.flags: the node writes UV animation rows, or the grayscale remap's solid cutoff.
constexpr uint16_t kParamsUvAnimation = 0x2;
constexpr uint16_t kParamsGrayscaleCutoff = 0x20;

// ndShaderParams_s.alphaToCoverageMode: alpha to mask with a half as the threshold, or dithered; off for any other.
constexpr uint8_t kAlphaToMaskHalf = 1;
constexpr uint8_t kAlphaToMaskDither = 2;
constexpr uint32_t kAlphaToMaskHalfOffsets = 0xAA;
constexpr uint32_t kAlphaToMaskDitherOffsets = 0x87;

// ndPixelShader_s.flags: the node keeps its pixel shader in the shadow pass (an alpha tested caster).
constexpr uint16_t kPixelShaderInShadowPass = 0x1;

// ndFurGeometry_s.furFlags: the shells are double sided; each shell takes its own frame of the fur colour.
constexpr uint32_t kFurDoubleSided = 0x1;
constexpr uint32_t kFurShellColour = 0x2;

// The fur's place from root to tip counts in sixteenths, whatever the shells.
constexpr int32_t kFurLayers = 16;

// The fur physics prepass' sphere (docs/re/fur.md 6.2): the anchor 2.5 hair lengths out along the normal, and a tip at
// most 2.3 hair lengths (times the basis' scale) from it, unless the scene graph gives its own (kScenegraphFlagFurSphere).
constexpr float kFurAnchorLengths = 2.5f;
constexpr float kFurReachLengths = 2.3f;

// The vertex constant registers the UV animation rows go to.
constexpr uint32_t kUvRowFirst = 32;
constexpr uint32_t kUvRowCount = 32;

// The gain the base colour of a sick or nonerez variant's fur is dimmed by (scenegraphInstColourDisplacement_s).
constexpr float kBaseFurGain = 0.6f;
constexpr uint8_t kNoVariantColour = 255;

constexpr int32_t kDrawModeSingleShadow = 1;  // the sun's shadow in one buffer (a shop's)
constexpr int32_t kDrawModeDualShadow = 2;
constexpr int32_t kDrawModeSpot = 5;      // a room's spot light and a second point light
constexpr int32_t kDrawModeDualSpot = 6;  // a room's two spot lights

// What the shadow maps are read with (docs/re/shaders.md): how far a point is pulled toward the light in each. The
// spot lights of draw mode 6 use the dual maps' biases; mode 5's spot and mode 1's sun the single map's
// (shadowbufferztrans).
constexpr float kInnerShadowBias = 0.0005f;
constexpr float kOuterShadowBias = 0.0007f;
constexpr float kSingleShadowBias = 0.005f;

// The pass bits scenegraphDrawBegin blends (the transparent half's).
constexpr uint32_t kPassOpaque = 0x1;
constexpr uint32_t kPassTransparent = 0x2;
constexpr uint32_t kPassTransparentLate = 0x4;
constexpr float kExtraLightScale = 0.4f;

// What is made once of a draw node and kept until the node goes: by the node, then by what it was made of (the technique,
// the list, the material). A node has a few such parts, so they are looked through in order.
template <typename Value>
class NodeCache {
 public:
  using Part = std::array<const void*, 2>;

  template <typename Build>
  Value Get(const ndGroup_s* node, const Part& part, Build&& build) {
    const std::lock_guard lock(mutex_);
    std::vector<Entry>& entries = nodes_[node];
    const auto found = std::ranges::find(entries, part, &Entry::part);
    return found != entries.end() ? found->value : entries.emplace_back(Entry{part, build()}).value;
  }

  // The node's values given to `let_go` and forgotten.
  template <typename LetGo>
  void Release(const ndGroup_s* node, LetGo&& let_go) {
    const std::lock_guard lock(mutex_);
    if (const auto found = nodes_.find(node); found != nodes_.end()) {
      for (const Entry& entry : found->second) {
        let_go(entry.value);
      }
      nodes_.erase(found);
    }
  }

 private:
  struct Entry {
    Part part;
    Value value;
  };

  std::mutex mutex_;
  std::unordered_map<const ndGroup_s*, std::vector<Entry>> nodes_;
};

// A mesh of a draw node on the GPU: the vertices a vertex buffer node gives a technique (the same vertices can be read
// through other swizzles), its blend shapes, or one of a geometry node's index lists.
struct NodeMesh {
  render::BufferId buffer;
  uint32_t count = 0;  // indices
};

NodeCache<NodeMesh>& Meshes() {
  static auto* const meshes = new NodeCache<NodeMesh>();
  return *meshes;
}

// The glowing parts of the geometry nodes (GlowPointsOf).
NodeCache<std::shared_ptr<const models::GlowPoints>>& Glows() {
  static auto* const glows = new NodeCache<std::shared_ptr<const models::GlowPoints>>();
  return *glows;
}

// The colours the vertex buffer nodes give their surfaces, by technique and material (LitTintOf).
NodeCache<std::array<float, 3>>& Tints() {
  static auto* const tints = new NodeCache<std::array<float, 3>>();
  return *tints;
}

// The vertices of a vertex buffer node an instance moves on the CPU each tick (its membranes write the instance's dynamic
// copy, avatarModelMembraneTickFromGraphicsThread): repacked from that copy into a buffer of their own, made once and
// given the new vertices each tick they moved (the upload lands ahead of the next frame's draws). A tick whose moved copy
// is the one of the tick before (membranes at rest) neither repacks nor uploads. A buffer holds what one technique's
// shader reads, as the unmoved meshes' do: the shadow pass' shader fetches the positions alone, so its vertices have no
// normals, texture coordinates or colours for the passes that shade the model.
class DynamicMeshes {
 public:
  // `moved` is the instance's moved copy of the node's vertices; `repack` gives them as their buffer holds them, empty
  // when there are none.
  template <typename Repack>
  render::BufferId Get(const scenegraphInst_s* inst, const ndGroup_s* node, const ndVertexShaderTechnique_s* technique, uint32_t tick, std::span<const float> moved, Repack&& repack) {
    const std::lock_guard lock(mutex_);
    Entry& entry = entries_[Key{inst, node, technique}];
    if (entry.buffer && (entry.tick == tick || std::ranges::equal(moved, entry.moved))) {
      entry.tick = tick;
      return entry.buffer;
    }
    entry.tick = tick;
    render::Renderer* const renderer = render::renderDeviceRenderer();
    std::vector<uint8_t> bytes = repack();
    if (bytes.empty() || renderer == nullptr) {
      return entry.buffer;
    }
    if (!entry.buffer) {
      entry.buffer = renderer->buffers().Create(std::move(bytes), models::BufferUse::kVertex, "moved vertices");
    } else {
      renderer->buffers().Update(entry.buffer, std::move(bytes));
    }
    entry.moved.assign(moved.begin(), moved.end());
    return entry.buffer;
  }

  void Release(const scenegraphInst_s* inst) {
    const std::lock_guard lock(mutex_);
    auto it = entries_.lower_bound(Key{inst, nullptr, nullptr});
    while (it != entries_.end() && it->first[0] == inst) {
      ReleaseBuffer(it->second.buffer);
      it = entries_.erase(it);
    }
  }

 private:
  using Key = std::array<const void*, 3>;  // the instance, its vertex buffer node and the technique

  struct Entry {
    render::BufferId buffer;
    uint32_t tick = 0;
    std::vector<float> moved;  // the moved copy the buffer was last given
  };

  static void ReleaseBuffer(render::BufferId buffer) {
    render::Renderer* const renderer = render::renderDeviceRenderer();
    if (buffer && renderer != nullptr) {
      renderer->buffers().Release(buffer);
    }
  }

  std::mutex mutex_;
  std::map<Key, Entry> entries_;
};

DynamicMeshes& Dynamic() {
  static DynamicMeshes* const meshes = new DynamicMeshes();
  return *meshes;
}

template <typename T>
std::vector<uint8_t> BytesOf(const std::vector<T>& values) {
  const auto* const bytes = reinterpret_cast<const uint8_t*>(values.data());
  return std::vector<uint8_t>(bytes, bytes + values.size() * sizeof(T));
}

// The node's vertices as the technique's shader reads them; none when the material table has no position for them. The
// CPU vertices are the node's own, or an instance's moved copy of them (data).
std::vector<uint8_t> RepackVertices(const ndVertexBuffer_s& node, const ndVertexShaderTechnique_s& technique, const models::VertexMaterial& material, const float* data = nullptr) {
  std::vector<models::CpuElement> elements;
  for (const ndVertexElement_s& element : std::span(node.elements.get(), node.numElements)) {
    elements.push_back({element.usage, element.usageIndex, element.numComponents, element.offsetFloats});
  }
  std::vector<models::ElementFetch> fetches;
  for (const ndVertexFetch_s& fetch : std::span(technique.fetches.get(), technique.numFetches)) {
    fetches.push_back({fetch.usage, fetch.usageIndex, fetch.stream, fetch.swizzle});
  }
  const models::CpuVertices source{data != nullptr ? data : node.vertices.get(), static_cast<uint32_t>(node.numVerticesPerStream), node.vertexStride / static_cast<uint32_t>(sizeof(float)), elements};
  std::vector<models::NativeVertex> vertices;
  if (!models::RepackVertices(source, fetches, material, &vertices) || vertices.empty()) {
    return {};
  }
  return BytesOf(vertices);
}

// The colour a node's vertex colours give its lit surface on average (the material's lit product takes vertex colour 0
// and colour 1 where its factors' bits 0 and 4 say so, render_model.hlsl Factors), for the ray traced bounce's surface
// colours (docs/native_sdl_raytracing.md 14.4); white when it takes neither. Worked out once a vertex buffer node and
// technique, and kept (Tints).
std::array<float, 3> LitTintOf(const ndVertexBuffer_s& node, const ndVertexShaderTechnique_s& technique, const models::VertexMaterial& material, const models::PixelMaterial& pixel) {
  constexpr uint16_t kColour0Lit = 1;
  constexpr uint16_t kColour1Lit = 16;
  std::array<float, 3> tint = {1.0f, 1.0f, 1.0f};
  if ((pixel.factors & (kColour0Lit | kColour1Lit)) == 0) {
    return tint;
  }
  return Tints().Get(&node.grp, {&technique, &pixel}, [&] {
    const std::vector<uint8_t> bytes = RepackVertices(node, technique, material);
    const size_t count = bytes.size() / sizeof(models::NativeVertex);
    if (count != 0) {
      double sum[2][3] = {};
      for (size_t v = 0; v < count; ++v) {
        models::NativeVertex vertex;
        std::memcpy(&vertex, bytes.data() + v * sizeof(vertex), sizeof(vertex));
        for (int k = 0; k < 2; ++k) {
          for (int c = 0; c < 3; ++c) {
            sum[k][c] += double((vertex.colour[k] >> (8 * c)) & 0xFFu) / 255.0;
          }
        }
      }
      for (int c = 0; c < 3; ++c) {
        const float colour0 = (pixel.factors & kColour0Lit) ? float(sum[0][c] / double(count)) : 1.0f;
        const float colour1 = (pixel.factors & kColour1Lit) ? float(sum[1][c] / double(count)) : 1.0f;
        tint[c] = colour0 * colour1;
      }
    }
    return tint;
  });
}

// The node's own vertices in a buffer of their own; none when the material table has no position for them.
NodeMesh BuildVertices(render::Renderer& renderer, const ndVertexBuffer_s& node, const ndVertexShaderTechnique_s& technique, const models::VertexMaterial& material) {
  std::vector<uint8_t> bytes = RepackVertices(node, technique, material);
  if (bytes.empty()) {
    return {};
  }
  return {renderer.buffers().Create(std::move(bytes), models::BufferUse::kVertex, "model vertices"), 0};
}

// An index list as a triangle list: a strip's triangles turned out, every other one the other way round, the flat ones
// left out.
NodeMesh BuildIndices(render::Renderer& renderer, const uint16_t* indices, uint32_t count, bool strip) {
  std::vector<uint16_t> list;
  if (!strip) {
    list.assign(indices, indices + count / 3 * 3);
  } else {
    uint32_t start = 0;
    for (uint32_t i = 0; i < count; ++i) {
      if (indices[i] == kStripRestart) {
        start = i + 1;
        continue;
      }
      if (i < start + 2) {
        continue;
      }
      uint16_t a = indices[i - 2], b = indices[i - 1];
      const uint16_t c = indices[i];
      if ((i - start) & 1) {
        std::swap(a, b);
      }
      if (a != b && b != c && a != c) {
        list.insert(list.end(), {a, b, c});
      }
    }
  }
  if (list.empty()) {
    return {};
  }
  const uint32_t size = static_cast<uint32_t>(list.size());
  if (size % 2 != 0) {
    list.push_back(0);  // a whole number of words, which the upload takes
  }
  return {renderer.buffers().Create(BytesOf(list), models::BufferUse::kIndex, "model indices"), size};
}

// A piece of emissive geometry this many triangles or more is a glowing part of its own (a bulb); fewer is a fleck left
// out. A node with fewer than two parts (or more than kGlowPartsMost) glows as a whole, as before.
constexpr uint32_t kGlowPartLeastTriangles = 8;
constexpr size_t kGlowPartsMost = 64;
constexpr size_t kGlowSamplesMost = 96;  // a part's vertices sampled for its colour

// The glowing parts of a geometry node whose material has an emissive texture (docs/native_deferred.md 11.11): its
// triangles' connected pieces (the CPU vertices and the node's own list, or its most detailed level), each with its
// middle, its size and samples of its vertices' UV in the emissive texture's set and their normal. None when the node is
// one piece, its pieces are too many, or its vertices have no position or UV.
std::shared_ptr<const models::GlowPoints> MakeGlowPoints(const ndGeometry_s& node, const ndVertexBuffer_s& vertices, const models::VertexMaterial& vertexMaterial, const models::MaterialTexture& emissive) {
  // The vertex element a role reads (a UV of one set).
  const auto element = [&](models::VertexRole role, uint8_t set) -> const ndVertexElement_s* {
    const auto input = std::find_if(vertexMaterial.inputs.begin(), vertexMaterial.inputs.end(), [&](const models::VertexInput& i) { return i.role == role && (set == 255 || i.set == set); });
    if (input == vertexMaterial.inputs.end()) {
      return nullptr;
    }
    const std::span<const ndVertexElement_s> elements(vertices.elements.get(), vertices.numElements);
    const auto found = std::find_if(elements.begin(), elements.end(), [&](const ndVertexElement_s& e) { return e.usage == input->usage && e.usageIndex == input->usage_index; });
    return found != elements.end() ? &*found : nullptr;
  };
  const ndVertexElement_s* const position = element(models::VertexRole::kPosition, 255);
  const ndVertexElement_s* const uv = element(models::VertexRole::kUv, emissive.uv_set == 255 ? 0 : emissive.uv_set);
  const ndVertexElement_s* const normal = element(models::VertexRole::kNormal, 255);
  const float* const data = vertices.vertices.get();
  const uint32_t count = static_cast<uint32_t>(std::max(vertices.numVerticesPerStream, 0));
  const uint32_t stride = vertices.vertexStride / static_cast<uint32_t>(sizeof(float));
  const uint16_t* list = node.indices;
  uint32_t length = node.numIndices;
  bool strip = node.primitiveType == kPrimitiveStrip;
  if (list == nullptr) {
    list = node.lods[0].indices;
    length = node.lods[0].numIndices;
    strip = false;
  }
  if (position == nullptr || uv == nullptr || position->numComponents < 3 || uv->numComponents < 2 || data == nullptr || count == 0 || list == nullptr || length < 3) {
    return nullptr;
  }
  // The triangles, a strip's turned out as BuildIndices turns them.
  std::vector<std::array<uint16_t, 3>> triangles;
  if (!strip) {
    for (uint32_t i = 0; i + 2 < length; i += 3) {
      triangles.push_back({list[i], list[i + 1], list[i + 2]});
    }
  } else {
    uint32_t start = 0;
    for (uint32_t i = 0; i < length; ++i) {
      if (list[i] == kStripRestart) {
        start = i + 1;
      } else if (i >= start + 2 && list[i - 2] != list[i - 1] && list[i - 1] != list[i] && list[i - 2] != list[i]) {
        triangles.push_back({list[i - 2], list[i - 1], list[i]});
      }
    }
  }
  // The connected pieces, by their vertices.
  std::vector<uint32_t> parent(count);
  for (uint32_t v = 0; v < count; ++v) {
    parent[v] = v;
  }
  const auto root = [&](uint32_t v) {
    while (parent[v] != v) {
      parent[v] = parent[parent[v]];
      v = parent[v];
    }
    return v;
  };
  for (const auto& t : triangles) {
    if (t[0] >= count || t[1] >= count || t[2] >= count) {
      return nullptr;
    }
    parent[root(t[1])] = root(t[0]);
    parent[root(t[2])] = root(t[0]);
  }
  std::map<uint32_t, uint32_t> sizes;  // a piece's triangles, by its root
  for (const auto& t : triangles) {
    ++sizes[root(t[0])];
  }
  std::map<uint32_t, std::vector<uint32_t>> pieces;  // a kept piece's vertices
  std::vector<bool> used(count, false);
  for (const auto& t : triangles) {
    for (const uint16_t v : t) {
      used[v] = true;
    }
  }
  for (uint32_t v = 0; v < count; ++v) {
    if (used[v] && sizes[root(v)] >= kGlowPartLeastTriangles) {
      pieces[root(v)].push_back(v);
    }
  }
  if (pieces.size() < 2 || pieces.size() > kGlowPartsMost) {
    return nullptr;
  }
  auto points = std::make_shared<models::GlowPoints>();
  for (const auto& [piece, members] : pieces) {
    models::GlowPoint point;
    for (const uint32_t v : members) {
      for (int axis = 0; axis < 3; ++axis) {
        point.centre[axis] += data[size_t(v) * stride + position->offsetFloats + axis] / float(members.size());
      }
    }
    for (const uint32_t v : members) {
      float d = 0.0f;
      for (int axis = 0; axis < 3; ++axis) {
        const float x = data[size_t(v) * stride + position->offsetFloats + axis] - point.centre[axis];
        d += x * x;
      }
      point.radius = std::max(point.radius, std::sqrt(d));
    }
    const size_t step = std::max<size_t>(1, members.size() / kGlowSamplesMost);
    for (size_t i = 0; i < members.size(); i += step) {
      const size_t at = size_t(members[i]) * stride;
      models::GlowSample sample;
      sample.uv[0] = data[at + uv->offsetFloats];
      sample.uv[1] = data[at + uv->offsetFloats + 1];
      if (normal != nullptr && normal->numComponents >= 3) {
        std::copy_n(&data[at + normal->offsetFloats], 3, sample.normal);
      }
      point.samples.push_back(sample);
    }
    points->push_back(std::move(point));
  }
  return points;
}

// A geometry node's glowing parts, made once and kept (Glows); none for a material without an emissive texture.
std::shared_ptr<const models::GlowPoints> GlowPointsOf(const ndGeometry_s& node, const ndVertexBuffer_s& vertices, const models::VertexMaterial& vertexMaterial, const models::PixelMaterial& pixelMaterial) {
  const models::MaterialTexture* const emissive = pixelMaterial.Find(models::TextureRole::kEmissive);
  return emissive != nullptr ? Glows().Get(&node.grp, {&pixelMaterial}, [&] { return MakeGlowPoints(node, vertices, vertexMaterial, *emissive); }) : nullptr;
}

// The frame of a texture to bind at a time of the scene (dbTextureSetTextureAtTime, 0x821FC670): the frame asked for,
// else the flipbook's.
uint16_t FrameOf(const db::dbTexture_s& texture, float seconds) {
  if (texture.numFrames <= 1) {
    return 0;
  }
  uint32_t frame = 0;
  if (texture.requiredFrame != db::kNoFrameRequired) {
    frame = texture.requiredFrame;
  } else if (texture.framesPerSecond != 0) {
    frame = static_cast<uint32_t>(static_cast<int64_t>(static_cast<float>(texture.framesPerSecond) * seconds)) % texture.numFrames;
  }
  return static_cast<uint16_t>(std::min<uint32_t>(frame, texture.numFrames - 1u));
}

// A colour word (red in the high byte) as floats.
void UnpackColour(uint32_t colour, float* out, int channels) {
  for (int i = 0; i < channels; ++i) {
    out[i] = static_cast<float>((colour >> (24 - i * 8)) & 0xFFu) / 255.0f;
  }
}

// The colour displacement of a shader params node for an instance: each of its displacements weighted by how much of it
// the instance blends in. The special ability's colour that says no more than the default stands for the variant's.
models::ColourDisplacement DisplacementOf(const scenegraphInst_s& inst, const ndShaderParams_s& node) {
  models::ColourDisplacement out;
  if (node.colourDisplacement == nullptr) {
    return out;
  }
  out.active = true;
  const uint32_t count = inst.colourDisplacementTable != nullptr ? std::min<uint32_t>(node.colourDisplacementSize, static_cast<uint32_t>(inst.colourDisplacementTableSize)) : 0;
  for (uint32_t i = 0; i < count; ++i) {
    const scenegraphInstColourDisplacement_s& entry = inst.colourDisplacementTable[i];
    if (!(entry.blend > 0.0f)) {
      continue;
    }
    uint32_t source = i;
    if (i == inst.specialAbilityColourIndex && inst.curVariantColourIndex != kNoVariantColour && std::memcmp(&node.colourDisplacement[i], &node.colourDisplacement[inst.defaultColourIndex], sizeof(ndShaderParamsColourDisplacement_s)) == 0) {
      source = inst.curVariantColourIndex;
    }
    const ndShaderParamsColourDisplacement_s& rows = node.colourDisplacement[source];
    const auto add = [&](float (&to)[4], const mlVec& row) {
      to[0] += entry.blend * row.x;
      to[1] += entry.blend * row.y;
      to[2] += entry.blend * row.z;
    };
    add(out.offset, rows.offset);
    add(out.gain, rows.gain);
    add(out.velvet_gain, rows.velvetGain);
    out.gain[3] += entry.blend * (entry.doesTargetRequireBaseFurGain != 0 ? kBaseFurGain : 1.0f);
  }
  return out;
}

// One instance's walk: the state the nodes set on the way down, and the draws it makes. The state stays set for the
// nodes after a subtree, as the console's device state did.
class Walk {
 public:
  Walk(render::Renderer& renderer, const dbScenegraph_s& sg, scenegraphInst_s& inst, const scenegraphDrawStaticWorkspace_s& workspace, uint32_t pass, uint32_t technique, float seconds, uint32_t alphaToMask, bool hasMembranes, uint32_t tick, models::ModelWork& work) : renderer_(renderer), sg_(sg), inst_(inst), workspace_(workspace), pass_(pass), technique_(technique), seconds_(seconds), work_(work), alphaToMask_(alphaToMask), hasMembranes_(hasMembranes), tick_(tick) {}

  // The nodes from `node` on: each that runs in the pass and is enabled, its children, then its siblings.
  void Nodes(const ndGroup_s* node) {
    for (; node != nullptr; node = node->sibling) {
      const bool enabled = (node->passMask & pass_) != 0 && (inst_.visArray == nullptr || inst_.visArray[node->id] != 0);
      if (enabled && Enter(*node)) {
        Nodes(node->child);
      }
    }
  }

  // Puts the draws marked to be drawn farthest first in that order, each in the place of another of them.
  void OrderFarFirst() {
    if (farFirst_.size() < 2) {
      return;
    }
    std::vector<FarDraw> order = farFirst_;
    std::ranges::stable_sort(order, std::ranges::greater(), &FarDraw::distance);
    std::vector<models::ModelDraw> draws;
    std::ranges::transform(order, std::back_inserter(draws), [&](const FarDraw& far) { return work_.draws[far.draw]; });
    for (size_t i = 0; i < draws.size(); ++i) {
      work_.draws[farFirst_[i].draw] = draws[i];
    }
  }

 private:
  // A draw to be ordered: its place among the work's and how far it is from the camera, squared.
  struct FarDraw {
    size_t draw = 0;
    float distance = 0.0f;
  };

  // How far a node's centre is from the camera, squared, moved as the first bone of its palette is.
  float DistanceTo(const ndGeometry_s& node) const {
    std::array<float, 3> place = {node.centre.x, node.centre.y, node.centre.z};
    if (boneCount_ != 0) {
      const float* const bone = &work_.bones[size_t{firstBone_} * 12];
      place = {Along(place, bone), Along(place, bone + 4), Along(place, bone + 8)};
    }
    float distance = 0.0f;
    for (int c = 0; c < 3; ++c) {
      const float away = place[0] * work_.world[0][c] + place[1] * work_.world[1][c] + place[2] * work_.world[2][c] + work_.world[3][c] - work_.camera_position[c];
      distance += away * away;
    }
    return distance;
  }

  static float Along(const std::array<float, 3>& place, const float* row) { return place[0] * row[0] + place[1] * row[1] + place[2] * row[2] + row[3]; }

  // A node's own part; false when its subtree does not draw.
  bool Enter(const ndGroup_s& node) {
    switch (node.type) {
      case kNodeVertexShader: return VertexShader(reinterpret_cast<const ndVertexShader_s&>(node));
      case kNodeVertexBuffer: VertexBuffer(reinterpret_cast<const ndVertexBuffer_s&>(node)); return true;
      case kNodePixelShader: return PixelShader(reinterpret_cast<const ndPixelShader_s&>(node));
      case kNodeShaderParams: ShaderParams(reinterpret_cast<const ndShaderParams_s&>(node)); return true;
      case kNodeRigidIndex: Palette(reinterpret_cast<const ndRigidIndex_s&>(node)); return true;
      case kNodeGeometry: Geometry(reinterpret_cast<const ndGeometry_s&>(node)); return true;
      case kNodeFurGeometry: FurGeometry(reinterpret_cast<const ndFurGeometry_s&>(node)); return true;
      default: return true;
    }
  }

  bool VertexShader(const ndVertexShader_s& node) {
    vertexTechnique_ = technique_ < node.numTechniques ? &node.techniques[technique_] : nullptr;
    vertexMaterial_ = vertexTechnique_ != nullptr ? renderer_.materials().Vertex(vertexTechnique_->hash) : nullptr;
    influences_ = node.numSkinningInfluences;
    return vertexMaterial_ != nullptr;
  }

  // In the shadow pass a pixel shader is bound only when the node asks for one (alpha tested casters); the lit
  // techniques always have one.
  bool PixelShader(const ndPixelShader_s& node) {
    if (work_.depth_only && (node.flags & kPixelShaderInShadowPass) == 0) {
      pixelMaterial_ = nullptr;
      return true;
    }
    pixelMaterial_ = technique_ < node.numTechniques ? renderer_.materials().Pixel(node.techniques[technique_]) : nullptr;
    return pixelMaterial_ != nullptr;
  }

  // The vertices, and the blend shape targets the instance's unit has sorted to the front, each target's deltas made
  // into a buffer at its first use.
  void VertexBuffer(const ndVertexBuffer_s& node) {
    vertexBuffer_ = &node;
    tips_ = TipsOfThisTick(node);
    blend_ = {};
    if (node.numBlendShapeInfluences == 0 || node.blendShapeIndex == kNoBlendShapeUnit || node.blendShapeIndex >= inst_.blendShapeArraySize) {
      return;
    }
    const scenegraphInstBlendShapeUnit_s& unit = inst_.blendShapeArray[node.blendShapeIndex];
    const uint32_t count = std::min({static_cast<uint32_t>(node.numBlendShapeInfluences), static_cast<uint32_t>(unit.sortedTargetListSize), models::kMaxBlendTargets});
    for (uint32_t k = 0; k < count; ++k) {
      const scenegraphInstBlendShapeUnitElement_s& element = unit.sortedTargetList[k];
      const auto targets = std::span(node.targets.get(), node.numTargets);
      const auto target = std::find_if(targets.begin(), targets.end(), [&](const ndVertexBufferTarget_s& t) { return t.stream == static_cast<uint32_t>(element.index) + 1; });
      if (target == targets.end() || element.weight == 0.0f) {
        break;
      }
      const NodeMesh deltas = Meshes().Get(&node.grp, {target->deltas.get()}, [&] {
        const std::vector<mlVec> values(target->deltas.get(), target->deltas.get() + node.numVerticesPerStream);
        return NodeMesh{renderer_.buffers().Create(BytesOf(values), models::BufferUse::kVertex, "model blend shape"), 0};
      });
      blend_.targets[k] = deltas.buffer;
      blend_.weights[k] = element.weight;
      blend_.count = k + 1;
    }
  }

  // The material's textures, by sampler in the order of the node's layers (their roles come from the pixel shader's
  // material), its colour displacement, alpha to mask, grayscale cutoff and UV animation.
  void ShaderParams(const ndShaderParams_s& node) {
    displacement_ = DisplacementOf(inst_, node);
    if (inst_.useOpaqueDithering == 0) {
      alphaToMask_ = node.alphaToCoverageMode == kAlphaToMaskHalf ? models::kAlphaToMaskOn | kAlphaToMaskHalfOffsets : node.alphaToCoverageMode == kAlphaToMaskDither ? models::kAlphaToMaskOn | kAlphaToMaskDitherOffsets : 0;
    }
    if ((node.flags & kParamsGrayscaleCutoff) != 0) {
      grayscaleCutoff_ = static_cast<float>(node.grayScaleSolidCutoff) / 255.0f;
    }
    if ((node.flags & kParamsUvAnimation) != 0) {
      for (const ndShaderParamsUvAnimation_s& animation : std::span(node.uniqueUVSetList.get(), node.uniqueUVSetList != nullptr ? node.numUniqueUVSets : 0)) {
        UvAnimation(animation);
      }
    }
    textures_ = {};
    layerTextures_.fill(kNoLayerTexture);
    for (uint32_t i = 0; i < std::min<uint32_t>(node.numLayers, models::kModelTextures); ++i) {
      const ndShaderParamsLayer_s& layer = node.layer[i];
      layerTextures_[i] = layer.texture;
      render::Sampling sampling;
      sampling.u = (layer.flags & kLayerWrapU) != 0 ? render::Address::kWrap : render::Address::kClampToEdge;
      sampling.v = (layer.flags & kLayerWrapV) != 0 ? render::Address::kWrap : render::Address::kClampToEdge;
      if (const db::dbTexture_s* const texture = TextureOf(layer.texture); texture != nullptr) {
        textures_[i] = {texture->renderTexture, FrameOf(*texture, seconds_), sampling};
      }
    }
  }

  // Whether the draw's emissive texture is a glow (ModelDraw::glows), by what the model is (models::GlowRule). Its own
  // colour texture again, or the artists' plain white fill (the slots they named "white_square", "white_square_2"), is
  // the game's self lighting of a character.
  bool Glows() const {
    const models::MaterialTexture* const emissive = pixelMaterial_->Find(models::TextureRole::kEmissive);
    if (emissive == nullptr || emissive->slot >= models::kModelTextures || !textures_[emissive->slot].texture) {
      return false;
    }
    if (work_.glow_rule == models::GlowRule::kAll || work_.glow_rule == models::GlowRule::kNever) {
      return work_.glow_rule == models::GlowRule::kAll;
    }
    const models::MaterialTexture* const albedo = pixelMaterial_->Find(models::TextureRole::kAlbedo);
    const bool own = albedo != nullptr && albedo->slot < models::kModelTextures && textures_[albedo->slot].texture == textures_[emissive->slot].texture;
    if (own) {
      return work_.glow_rule == models::GlowRule::kPinata;
    }
    const char* const name = MappingName(layerTextures_[emissive->slot]);
    return name == nullptr || !std::string_view(name).starts_with("white_square");
  }

  // How much of a mod's glow the model shows (docs/native_fabric_variants.md 4.5), by the rules of the game's own glow: none
  // on a sour pinata, and on a wild one, which the game greys, as much as it is not wild any more, whatever it wears.
  float GlowShare() const { return work_.glow_rule == models::GlowRule::kNever ? 0.0f : 1.0f - std::clamp(inst_.grayscaleRemappingValue, 0.0f, 1.0f); }

  // The draw as the look its model wears has it (docs/native_fabric_variants.md 4): the look's pictures over the draw's
  // colour texture, a fur's or the albedo, read with that texture's UVs; the look's velvet, when it has its own, in the place
  // of the game's tint; no grey when it is the wild look itself; and a patterned draw's own glow, unless it stays, off once
  // the look is half in.
  void Wear(const models::PatternLook& look, float blend, models::ModelDraw& draw) const {
    for (const models::TextureRole role : {models::TextureRole::kFurColour, models::TextureRole::kAlbedo}) {
      const models::MaterialTexture* const texture = pixelMaterial_->Find(role);
      if (draw.pattern.picture != nullptr || texture == nullptr || texture->slot >= models::kModelTextures) {
        continue;
      }
      if (const models::PatternPicture* const picture = models::PatternOver(look, MappingName(layerTextures_[texture->slot])); picture != nullptr) {
        draw.pattern = {.picture = picture, .sampling = textures_[texture->slot].sampling, .uv_set = texture->uv_set, .glow = picture->glow * GlowShare() * blend, .metal = picture->metal * blend};
      }
    }
    if (look.own_velvet) {
      if (!draw.displacement.active) {
        draw.displacement = {.gain = {1.0f, 1.0f, 1.0f, 1.0f}, .velvet_gain = {1.0f, 1.0f, 1.0f, 0.0f}, .active = true};
      }
      for (size_t c = 0; c < look.velvet.size(); ++c) {
        draw.displacement.velvet_gain[c] += (look.velvet[c] - draw.displacement.velvet_gain[c]) * blend;
      }
    }
    draw.grayscale = draw.grayscale && !look.own_wild;
    draw.glows = draw.glows && (draw.pattern.picture == nullptr || look.keep_game_glow || blend < 0.5f);
  }

  // The name of the texture that gives the draw its colour, a fur's or the albedo; null for a draw without one.
  const char* ColourTextureName() const {
    for (const models::TextureRole role : {models::TextureRole::kFurColour, models::TextureRole::kAlbedo}) {
      if (const models::MaterialTexture* const texture = pixelMaterial_->Find(role); texture != nullptr && texture->slot < models::kModelTextures) {
        return MappingName(layerTextures_[texture->slot]);
      }
    }
    return nullptr;
  }

  // Whether any part of the model turns grey on a wild pinata: worked out at the first part that asks, a coat's.
  bool Greys() {
    if (!greys_) {
      greys_ = AnyGreys(sg_.sgRoot->child);
    }
    return *greys_;
  }

  bool AnyGreys(const ndGroup_s* node) const {
    for (; node != nullptr; node = node->sibling) {
      if (node->type == kNodePixelShader) {
        const auto& shader = reinterpret_cast<const ndPixelShader_s&>(*node);
        const models::PixelMaterial* const material = technique_ < shader.numTechniques ? renderer_.materials().Pixel(shader.techniques[technique_]) : nullptr;
        if (material != nullptr && (material->features & models::kFeatureGrayscale) != 0) {
          return true;
        }
      }
      if (AnyGreys(node->child)) {
        return true;
      }
    }
    return false;
  }

  // The name of a texture mapping; null without one.
  const char* MappingName(uint32_t mapping) const { return mapping < static_cast<uint32_t>(sg_.textureMappingSize) ? sg_.textureMapping[mapping].get() : nullptr; }

  // An instance's texture, by its texture mapping; null without one.
  const db::dbTexture_s* TextureOf(uint32_t index) const { return index < static_cast<uint32_t>(inst_.textureTableSize) ? inst_.textureTable[index].currentTexture.get() : nullptr; }

  // A UV animation (ndShaderParams_Render, 0x82271D10, docs/re/models.md 5.4): the two rows at its register, a turn by
  // rotation * t about the pivot (a, b), then scrolling.
  void UvAnimation(const ndShaderParamsUvAnimation_s& animation) {
    if (animation.reg < kUvRowFirst || animation.reg + 1 >= kUvRowFirst + kUvRowCount) {
      return;
    }
    const float angle = animation.rotation * seconds_;
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    const float scrollU = std::fmod(animation.scrollU * seconds_, 1.0f);
    const float scrollV = std::fmod(animation.scrollV * seconds_, 1.0f);
    UvRow& u = uvRows_[animation.reg - kUvRowFirst];
    UvRow& v = uvRows_[animation.reg - kUvRowFirst + 1];
    u = {true, {c, -s, scrollU - (c - s + 1.0f) * animation.a, 0.0f}};
    v = {true, {s, c, scrollV - (s + c + 1.0f) * animation.b, 0.0f}};
  }

  // The palette's matrices from the instance's pose, each bone three rows a position is multiplied by.
  void Palette(const ndRigidIndex_s& node) {
    firstBone_ = static_cast<uint32_t>(work_.bones.size() / 12);
    boneCount_ = 0;
    if (inst_.posePtr == nullptr) {
      return;
    }
    for (const uint16_t joint : std::span(node.joints.get(), node.numJoints)) {
      const mlMtx44& matrix = inst_.posePtr[joint];
      for (int column = 0; column < 3; ++column) {
        for (int row = 0; row < 4; ++row) {
          work_.bones.push_back(matrix.m[row][column]);
        }
      }
      ++boneCount_;
    }
  }

  void Geometry(const ndGeometry_s& node) {
    if (!MakeDraw(node, work_.draws.emplace_back())) {
      work_.draws.pop_back();
    } else if ((node.flags & kGeometryFarFirst) != 0) {
      farFirst_.push_back({work_.draws.size() - 1, DistanceTo(node)});
    }
  }

  // A fur draw (docs/re/fur.md 5): the base in the opaque and shadow passes; the shells in the transparent one, from the
  // innermost out, a sixteenth of the hair's length apart, each with its own frame of the fur's mask (and colour).
  void FurGeometry(const ndFurGeometry_s& node) {
    models::ModelDraw base;
    if (!MakeDraw(node.geometry, base)) {
      return;
    }
    const int32_t shells = std::min(workspace_.furLayerJump, kFurLayers);
    if ((pass_ & kPassOpaque) != 0) {
      base.fur.layer = -1.0f;
      base.fur.tip = static_cast<float>(kFurLayers - shells) / static_cast<float>(kFurLayers);
      work_.draws.push_back(base);
    }
    if ((pass_ & kPassTransparent) == 0 || workspace_.drawMode >= static_cast<int32_t>(kDrawModeLastPass) || workspace_.isFurEnabled == 0) {
      return;
    }
    // The Fur Layers option draws at most that many of the shells, spread from the innermost to the outermost, so the
    // fur keeps its length; 0 leaves the base alone.
    const int32_t wanted = render::quality::FurLayers();
    const bool masked = render::quality::FurStyleMode() == render::quality::FurStyle::kMasked;
    for (int32_t k = 1; k <= shells; ++k) {
      if (!render::quality::LayerDrawn(k, 1, shells, wanted)) {
        continue;
      }
      models::ModelDraw& shell = work_.draws.emplace_back(base);
      shell.fur.offset = node.hairLength * static_cast<float>(k) / static_cast<float>(kFurLayers);
      shell.fur.layer = 1.0f;
      shell.fur.shell = static_cast<float>(k) / static_cast<float>(kFurLayers);
      shell.fur.masked = masked;
      shell.fur_tips = tips_;
      shell.fur.tip = static_cast<float>(kFurLayers - shells + k) / static_cast<float>(kFurLayers);
      if ((node.furFlags & kFurDoubleSided) != 0) {
        shell.cull = models::ModelCull::kNone;
      }
      ShellTexture(node.shellTexture, k - 1, shell.textures[0]);
      if ((node.furFlags & kFurShellColour) != 0) {
        ShellTexture(node.shellNormalTexture, k - 1, shell.textures[1]);
      }
    }
  }

  // A shell's frame of one of the instance's textures, sampled as the slot was.
  void ShellTexture(uint32_t index, int32_t frame, render::TextureRef& slot) const {
    if (const db::dbTexture_s* const texture = TextureOf(index); texture != nullptr) {
      slot.texture = texture->renderTexture;
      slot.frame = static_cast<uint16_t>(std::clamp<int32_t>(frame, 0, std::max<int32_t>(texture->numFrames, 1) - 1));
    }
  }

  // The tips the fur physics prepass wrote for a vertex buffer node that carries them (pass bit 0x10) this tick: this
  // tick's buffer of the pair (the console's stream from inst[82 + inst[84]] under VS b0, which needs the prepass to
  // have run this tick); none otherwise.
  render::BufferId TipsOfThisTick(const ndVertexBuffer_s& node) const {
    if ((node.grp.passMask & kPassMaskFur) == 0 || inst_.tickOfLastExportUpdate != static_cast<int32_t>(tick_)) {
      return {};
    }
    const Ptr<gpu::D3DVertexBuffer>* const buffers = inst_.exportVertexBufferArray[inst_.curVertexBufferExportTargetIdx & 1];
    const gpu::D3DVertexBuffer* const tips = buffers != nullptr ? buffers[node.grp.id].get() : nullptr;
    return tips != nullptr ? tips->gpu : render::BufferId{};
  }

  // The vertices of a dynamic vertex buffer node in a model with membranes, as the instance's membranes moved them this
  // tick; none for every other node, or with the membrane motion option off (it draws the node's own).
  NodeMesh MovedVertices() const {
    if (!hasMembranes_ || vertexBuffer_->isDynamic == 0 || inst_.dynamicVertexBuffer[0] == nullptr || inst_.dynamicVertexBufferNodeOffsetArray == nullptr || !render::renderDeviceMembraneMotion()) {
      return {};
    }
    const auto* data = reinterpret_cast<const float*>(inst_.dynamicVertexBuffer[0].get() + inst_.dynamicVertexBufferNodeOffsetArray[vertexBuffer_->grp.id]);
    const std::span<const float> moved(data, size_t(vertexBuffer_->numVerticesPerStream) * (vertexBuffer_->vertexStride / sizeof(float)));
    const render::BufferId buffer = Dynamic().Get(&inst_, &vertexBuffer_->grp, vertexTechnique_, tick_, moved, [&] { return RepackVertices(*vertexBuffer_, *vertexTechnique_, *vertexMaterial_, data); });
    return {buffer, 0};
  }

  // The geometry node's draw with the state the nodes before it set; false when it draws nothing.
  bool MakeDraw(const ndGeometry_s& node, models::ModelDraw& draw) {
    if (vertexMaterial_ == nullptr || vertexBuffer_ == nullptr || (pixelMaterial_ == nullptr && !work_.depth_only)) {
      return false;
    }
    const NodeMesh moved = MovedVertices();
    const NodeMesh vertices = moved.buffer ? moved : Meshes().Get(&vertexBuffer_->grp, {vertexTechnique_}, [&] { return BuildVertices(renderer_, *vertexBuffer_, *vertexTechnique_, *vertexMaterial_); });
    uint32_t trim = 0;
    const NodeMesh indices = Indices(node, &trim);
    if (!vertices.buffer || indices.count <= trim) {
      return false;
    }
    draw.vertices = vertices.buffer;
    draw.indices = indices.buffer;
    draw.index_count = indices.count - trim;
    draw.cull = (node.flags & kGeometryDoubleSided) != 0 ? models::ModelCull::kNone : workspace_.cullMode == 0 ? models::ModelCull::kBackCounterClockwiseFront : workspace_.cullMode == 1 ? models::ModelCull::kBackClockwiseFront : models::ModelCull::kNone;
    draw.material = pixelMaterial_;
    draw.textures = textures_;
    if (pixelMaterial_ != nullptr && !work_.depth_only) {
      draw.glows = Glows();
      draw.glow_points = GlowPointsOf(node, *vertexBuffer_, *vertexMaterial_, *pixelMaterial_);
      // The bounce's surface colour takes the vertex colours (worked out only while the bounce is on).
      if (render::quality::RayBounce() > 0.0f) {
        draw.lit_tint = LitTintOf(*vertexBuffer_, *vertexTechnique_, *vertexMaterial_, *pixelMaterial_);
      }
    }
    draw.billboard = vertexMaterial_->billboard;
    draw.displacement = displacement_;
    draw.blend = blend_;
    draw.alpha_to_mask = alphaToMask_;
    draw.grayscale = inst_.grayscaleRemappingValue > 0.0f;
    draw.grayscale_kept = 1.0f - inst_.grayscaleRemappingValue;
    draw.grayscale_cutoff = grayscaleCutoff_;
    if (work_.worn && pixelMaterial_ != nullptr) {
      Wear(*work_.worn.look, std::clamp(work_.worn.blend, 0.0f, 1.0f), draw);
    }
    if (work_.coats != nullptr && pixelMaterial_ != nullptr) {
      draw.coat = models::CoatOver(*work_.coats, ColourTextureName(), models::IsHide(*pixelMaterial_, Greys()));
      draw.grayscale = draw.grayscale && draw.coat == nullptr;
    }
    for (uint32_t set = 0; set < draw.uv_animation.size(); ++set) {
      ReadUvRow(vertexMaterial_->uv_animation_rows[set][0], draw.uv_animation[set].u);
      ReadUvRow(vertexMaterial_->uv_animation_rows[set][1], draw.uv_animation[set].v);
    }
    if (vertexMaterial_->skinned && boneCount_ != 0) {
      const bool weighted = std::any_of(vertexMaterial_->inputs.begin(), vertexMaterial_->inputs.end(), [](const models::VertexInput& input) { return input.role == models::VertexRole::kBoneIndices; });
      draw.skinning = !weighted ? models::ModelSkinning::kRigid : vertexMaterial_->direct_bones ? models::ModelSkinning::kWeightedDirect : models::ModelSkinning::kWeighted;
      draw.first_bone = firstBone_;
      draw.bone_count = boneCount_;
      draw.bone_influences = influences_;
    }
    return true;
  }

  // The row a UV set is moved by, when a node before the draw wrote its register (0 for a set that is not animated).
  void ReadUvRow(uint32_t reg, float (&row)[4]) const {
    if (reg >= kUvRowFirst && reg < kUvRowFirst + kUvRowCount && uvRows_[reg - kUvRowFirst].written) {
      std::copy_n(uvRows_[reg - kUvRowFirst].row, 4, row);
    }
  }

  // The node's own index list, or the level of detail its instance picked; the shadow pass leaves out the triangles at
  // its end that cast none (trim, in indices).
  NodeMesh Indices(const ndGeometry_s& node, uint32_t* trim) {
    const uint16_t* list = node.indices;
    uint32_t count = node.numIndices;
    uint32_t trimmed = node.shadowTrim;
    bool strip = node.primitiveType == kPrimitiveStrip;
    if (list == nullptr) {
      const int32_t level = inst_.lodUnitArray != nullptr ? inst_.lodUnitArray[node.grp.id].lodLevel & (static_cast<int32_t>(kGeometryLodLevels) - 1) : 0;
      list = node.lods[level].indices;
      count = node.lods[level].numIndices;
      trimmed = node.lods[level].shadowTrim;
      strip = false;
    }
    if (list == nullptr || count < 3) {
      return {};
    }
    *trim = work_.depth_only && !strip ? trimmed * 3 : 0;
    return Meshes().Get(&node.grp, {list}, [&] { return BuildIndices(renderer_, list, count, strip); });
  }

  struct UvRow {
    bool written = false;
    float row[4] = {};
  };

  static constexpr uint32_t kNoLayerTexture = 0xFFFFFFFFu;

  render::Renderer& renderer_;
  const dbScenegraph_s& sg_;
  scenegraphInst_s& inst_;
  const scenegraphDrawStaticWorkspace_s& workspace_;
  const uint32_t pass_;
  const uint32_t technique_;
  const float seconds_;
  models::ModelWork& work_;

  const ndVertexShaderTechnique_s* vertexTechnique_ = nullptr;
  const models::VertexMaterial* vertexMaterial_ = nullptr;
  const models::PixelMaterial* pixelMaterial_ = nullptr;
  const ndVertexBuffer_s* vertexBuffer_ = nullptr;
  render::BufferId tips_;  // the current vertex buffer node's simulated tips this tick, none without
  std::array<render::TextureRef, models::kModelTextures> textures_{};
  std::array<uint32_t, models::kModelTextures> layerTextures_{};  // each layer's texture mapping
  models::ColourDisplacement displacement_;
  models::BlendShapes blend_;
  std::array<UvRow, kUvRowCount> uvRows_{};
  uint32_t alphaToMask_;
  std::vector<FarDraw> farFirst_;
  std::optional<bool> greys_;  // Greys, once a part asked
  bool hasMembranes_;  // the scene graph has membrane units: its dynamic nodes draw the instance's moved vertices
  uint32_t tick_;      // the captured state's tick, the moved vertices' age
  float grayscaleCutoff_ = 0.0f;
  uint32_t influences_ = 0;
  uint32_t firstBone_ = 0;
  uint32_t boneCount_ = 0;
};

// The tip buffer of a vertex buffer node of an instance on the GPU (gpu::D3DVertexBuffer::gpu), cleared as the
// console's were (docs/re/fur.md 6.3: the first frame pulls the tips toward the world's origin), made at its first use.
render::BufferId GpuTips(render::Renderer& renderer, gpu::D3DVertexBuffer* buffer) {
  if (buffer == nullptr) {
    return {};
  }
  if (!buffer->gpu) {
    buffer->gpu = renderer.buffers().Create(std::vector<uint8_t>(buffer->bytes.size(), 0), models::BufferUse::kComputeVertex, "fur tips");
  }
  return buffer->gpu;
}

// A vertex buffer node's blend shape deltas for the prepass: every target's float3 a vertex, one target after another
// in the node's order, made at the first use.
NodeMesh AllDeltas(render::Renderer& renderer, const ndVertexBuffer_s& node) {
  return Meshes().Get(&node.grp, {node.targets.get()}, [&] {
    std::vector<mlVec> values;
    for (const ndVertexBufferTarget_s& target : std::span(node.targets.get(), node.numTargets)) {
      values.insert(values.end(), target.deltas.get(), target.deltas.get() + node.numVerticesPerStream);
    }
    return NodeMesh{renderer.buffers().Create(BytesOf(values), models::BufferUse::kVertex, "fur blend shapes"), 0};
  });
}

// meLinearFurPhysicsPrerender (0x822767F8, docs/re/fur.md 6.2): the prepass walk of an instance with the fur physics
// technique, pass mask 0x10: the vertex shader nodes pick the technique's shader (and its stiffness), the vertex buffer
// nodes the pair of tip buffers this tick writes and reads, the rigid index nodes the palette, and each fur geometry
// node becomes a dispatch over its triangle list (the single list, or level of detail 0). Plain geometry, shader params
// and pixel shaders take no part. A dynamic node is simulated from its own vertices, not the ones its membranes moved.
class FurPrepassWalk {
 public:
  FurPrepassWalk(render::Renderer& renderer, scenegraphInst_s& inst, const dbScenegraph_s& sg, uint32_t technique, bool running, models::FurPhysicsWork& work) : renderer_(renderer), inst_(inst), sg_(sg), technique_(technique), running_(running), work_(work) {}

  void Nodes(const ndGroup_s* node) {
    for (; node != nullptr; node = node->sibling) {
      const bool enabled = (node->passMask & kPassMaskFur) != 0 && (inst_.visArray == nullptr || inst_.visArray[node->id] != 0);
      if (enabled && Enter(*node)) {
        Nodes(node->child);
      }
    }
  }

 private:
  bool Enter(const ndGroup_s& node) {
    switch (node.type) {
      case kNodeVertexShader: return VertexShader(reinterpret_cast<const ndVertexShader_s&>(node));
      case kNodeVertexBuffer: VertexBuffer(reinterpret_cast<const ndVertexBuffer_s&>(node)); return true;
      case kNodeRigidIndex: Palette(reinterpret_cast<const ndRigidIndex_s&>(node)); return true;
      case kNodeFurGeometry: FurGeometry(reinterpret_cast<const ndFurGeometry_s&>(node)); return true;
      default: return true;
    }
  }

  // The technique's prepass shader; a node without one skips its subtree.
  bool VertexShader(const ndVertexShader_s& node) {
    technique_node_ = technique_ < node.numTechniques ? &node.techniques[technique_] : nullptr;
    material_ = technique_node_ != nullptr ? renderer_.materials().Vertex(technique_node_->hash) : nullptr;
    influences_ = node.numSkinningInfluences;
    return material_ != nullptr;
  }

  // This tick's tips (written) and the last tick's (read), the vertices as the prepass reads them, and the blend shapes.
  void VertexBuffer(const ndVertexBuffer_s& node) {
    vertexBuffer_ = &node;
    tips_ = {};
    previous_ = {};
    blend_ = {};
    const Ptr<gpu::D3DVertexBuffer>* const written = inst_.exportVertexBufferArray[inst_.curVertexBufferExportTargetIdx & 1];
    const Ptr<gpu::D3DVertexBuffer>* const read = inst_.exportVertexBufferArray[inst_.curVertexBufferExportSourceIdx & 1];
    if (written != nullptr && read != nullptr) {
      tips_ = GpuTips(renderer_, written[node.grp.id].get());
      previous_ = GpuTips(renderer_, read[node.grp.id].get());
    }
    if (node.numBlendShapeInfluences == 0 || node.blendShapeIndex == kNoBlendShapeUnit || node.blendShapeIndex >= inst_.blendShapeArraySize) {
      return;
    }
    const scenegraphInstBlendShapeUnit_s& unit = inst_.blendShapeArray[node.blendShapeIndex];
    const uint32_t count = std::min({static_cast<uint32_t>(node.numBlendShapeInfluences), static_cast<uint32_t>(unit.sortedTargetListSize), models::kMaxBlendTargets});
    const auto targets = std::span(node.targets.get(), node.numTargets);
    for (uint32_t k = 0; k < count; ++k) {
      const scenegraphInstBlendShapeUnitElement_s& element = unit.sortedTargetList[k];
      const auto target = std::find_if(targets.begin(), targets.end(), [&](const ndVertexBufferTarget_s& t) { return t.stream == static_cast<uint32_t>(element.index) + 1; });
      if (target == targets.end() || element.weight == 0.0f) {
        break;
      }
      blend_.targets[k] = static_cast<uint32_t>(target - targets.begin());
      blend_.weights[k] = element.weight;
      blend_.count = k + 1;
    }
    if (blend_.count != 0) {
      blend_.deltas = AllDeltas(renderer_, node).buffer;
    }
  }

  void Palette(const ndRigidIndex_s& node) {
    firstBone_ = static_cast<uint32_t>(work_.bones.size() / 12);
    boneCount_ = 0;
    if (inst_.posePtr == nullptr) {
      return;
    }
    for (const uint16_t joint : std::span(node.joints.get(), node.numJoints)) {
      const mlMtx44& matrix = inst_.posePtr[joint];
      for (int column = 0; column < 3; ++column) {
        for (int row = 0; row < 4; ++row) {
          work_.bones.push_back(matrix.m[row][column]);
        }
      }
      ++boneCount_;
    }
  }

  // One dispatch: c5.z the hair length, c253.x and .y the anchor and the reach (the scene graph's own sphere when it
  // gives one), the time blend's share of last frame's tip.
  void FurGeometry(const ndFurGeometry_s& node) {
    if (material_ == nullptr || vertexBuffer_ == nullptr || !tips_ || !previous_) {
      return;
    }
    const NodeMesh vertices = Meshes().Get(&vertexBuffer_->grp, {technique_node_}, [&] { return BuildVertices(renderer_, *vertexBuffer_, *technique_node_, *material_); });
    const ndGeometry_s& geometry = node.geometry;
    const uint16_t* list = geometry.indices;
    uint32_t count = geometry.numIndices;
    bool strip = geometry.primitiveType == kPrimitiveStrip;
    if (list == nullptr) {
      list = geometry.lods[0].indices;
      count = geometry.lods[0].numIndices;
      strip = false;
    }
    if (!vertices.buffer || list == nullptr || count < 3) {
      return;
    }
    const NodeMesh indices = Meshes().Get(&geometry.grp, {list}, [&] { return BuildIndices(renderer_, list, count, strip); });
    if (!indices.buffer) {
      return;
    }
    const float length = node.hairLength;
    const bool own = (sg_.flags & kScenegraphFlagFurSphere) != 0;
    models::FurPhysicsDispatch dispatch;
    dispatch.vertices = vertices.buffer;
    dispatch.indices = indices.buffer;
    dispatch.index_count = indices.count;
    dispatch.previous = previous_;
    dispatch.tips = tips_;
    dispatch.vertex_count = static_cast<uint32_t>(vertexBuffer_->numVerticesPerStream);
    dispatch.deltas = blend_.deltas;
    dispatch.blend_count = blend_.count;
    dispatch.blend_targets = blend_.targets;
    dispatch.blend_weights = blend_.weights;
    dispatch.length = length;
    dispatch.anchor = length * (own ? sg_.furPhysicsSphereConstraintOffset : kFurAnchorLengths);
    dispatch.reach = scenegraphDrawGetBasisMtxScale() * length * (own ? sg_.furPhysicsSphereConstraintRadius : kFurReachLengths);
    dispatch.keep = running_ ? material_->fur_stiffness : 1.0f;
    if (material_->skinned && boneCount_ != 0) {
      const bool weighted = std::any_of(material_->inputs.begin(), material_->inputs.end(), [](const models::VertexInput& input) { return input.role == models::VertexRole::kBoneIndices; });
      dispatch.skinning = !weighted ? models::ModelSkinning::kRigid : material_->direct_bones ? models::ModelSkinning::kWeightedDirect : models::ModelSkinning::kWeighted;
      dispatch.first_bone = firstBone_;
      dispatch.bone_count = boneCount_;
      dispatch.bone_influences = influences_;
    }
    work_.dispatches.push_back(dispatch);
  }

  struct Blend {
    std::array<uint32_t, models::kMaxBlendTargets> targets{};
    std::array<float, models::kMaxBlendTargets> weights{};
    uint32_t count = 0;
    render::BufferId deltas;
  };

  render::Renderer& renderer_;
  scenegraphInst_s& inst_;
  const dbScenegraph_s& sg_;
  const uint32_t technique_;
  const bool running_;  // the game's time runs: the target keeps the stiffness' share of the last tip (else all of it)
  models::FurPhysicsWork& work_;

  const ndVertexShaderTechnique_s* technique_node_ = nullptr;
  const models::VertexMaterial* material_ = nullptr;
  const ndVertexBuffer_s* vertexBuffer_ = nullptr;
  render::BufferId tips_;
  render::BufferId previous_;
  Blend blend_;
  uint32_t influences_ = 0;
  uint32_t firstBone_ = 0;
  uint32_t boneCount_ = 0;
};

// The instance's light and colour, from the captured render state (docs/re/frame.md 4.2) and the instance's own.
void FillLight(const rendermanager::rendermanagerGlobalState_s& state, const dbScenegraph_s& sg, const scenegraphInst_s& inst, int32_t drawMode, models::ModelWork& work) {
  const ml::mlVec& sun = state.sunDirection;
  const float length = Length(sun);
  const float scale = length > 0.0f ? 1.0f / length : 0.0f;
  work.sun_direction[0] = sun.x * scale;
  work.sun_direction[1] = sun.y * scale;
  work.sun_direction[2] = sun.z * scale;
  std::memcpy(work.sun_colour, &state.sunColour, sizeof(work.sun_colour));
  std::memcpy(work.ambient, (sg.flags & kScenegraphFlagModelAmbient) != 0 ? &state.modelAmbient : &state.ambient, sizeof(work.ambient));
  if (inst.isAmbientOverrideEnabled != 0) {
    UnpackColour(inst.ambientOverride, work.ambient, 3);
  }
  if (inst.solidColourEnabled != 0) {
    UnpackColour(inst.solidColour, work.solid_colour, 4);
  }
  // The garden's technique adds the sky's light from the sun's other side.
  if (drawMode == kDrawModeDualShadow) {
    const float sky[3] = {state.skyAmbient.x, state.skyAmbient.y, state.skyAmbient.z};
    for (int i = 0; i < 3; ++i) {
      work.extra_colour[i] = kExtraLightScale * sky[i];
    }
  }
  work.tone_map = state.screenMaskValid != 0;
  work.environment = inst.enableReflectedColour != 0;
  const ml::mlVec& camera = state.cameraPosition;
  work.camera_position[0] = camera.x;
  work.camera_position[1] = camera.y;
  work.camera_position[2] = camera.z;
}

// The deferred renderer's improved lighting (docs/native_deferred.md 11.8). The light types the game draws as shafts (a
// spot, a projector) light only through their shafts and the rooms' own maths; the rest are points.
constexpr int32_t kLightTypeSpot = 1;
constexpr int32_t kLightTypeProjector = 2;
// How bright the scene's lights are against their colour and intensity (the game gave most no shader at all, so their
// colours were never tuned to light), and how far they reach against their radius.
constexpr float kGardenLightGain = 1.25f;
constexpr float kGardenLightReach = 1.0f;
// A pool light the game gave no colour (the cursor's glow) lights warm, brighter and further than its radius: the game's
// own pool only lifts the night's darkness, so this is what lights the pinatas and the grass round it.
constexpr float kUncolouredPool[3] = {1.0f, 0.82f, 0.55f};
constexpr float kUncolouredPoolGain = 1.3f;
constexpr float kUncolouredPoolReach = 1.25f;
// A model's own light (a lantern's, a lamp post's, an oil lamp's, a pinata home's) left at one of the two colours the
// game's tools gave a light by default, plain white or the pale blue (0.097, 0.488, 1.0): the game drew these as halos
// and never lit with them, so their colour was never chosen. At night they glow as warm lamps, reaching the ground below
// them, in the night's glow only (by day the sun outshines them, and lit in the scene the white ones flooded the lawn).
constexpr float kDefaultBlue[3] = {0.097f, 0.488f, 1.0f};
constexpr float kLampColour[3] = {1.0f, 0.72f, 0.38f};
constexpr float kLampGain = 1.1f;
constexpr float kLampReach = 1.8f;

// Whether a light's colour is one of the tools' two defaults.
bool DefaultLightColour(const ml::mlVec4& colour) {
  const bool white = colour.x == 1.0f && colour.y == 1.0f && colour.z == 1.0f;
  const bool blue = std::fabs(colour.x - kDefaultBlue[0]) < 0.005f && std::fabs(colour.y - kDefaultBlue[1]) < 0.005f && colour.z == kDefaultBlue[2];
  return white || blue;
}

// The light a mod's avatar carries, as bright as its author made it: neither the option's strength nor the rules for the
// game's own lights, whose colours were never chosen to light, are for it.
render::deferred::PointLight LightOfMod(const rendermanager::rendermanagerPointLights_s& points, int32_t i) {
  render::deferred::PointLight light;
  light.position[0] = points.positionAndReach[i].x;
  light.position[1] = points.positionAndReach[i].y;
  light.position[2] = points.positionAndReach[i].z;
  light.reach = points.radius[i];
  light.colour[0] = points.colour[i].x;
  light.colour[1] = points.colour[i].y;
  light.colour[2] = points.colour[i].z;
  light.authored = true;
  light.cone = std::bit_cast<uint32_t>(points.colour[i].w);
  return light;
}

// A captured state's point lights for Garden Lights, made once for each state and tick and shared by every instance
// drawn with it: each light that is on, a point at its place with its radius, its colour times its keyframed intensity
// and the option's strength. While Garden Lights is off only the mods' lights are in it. Copies of the captured state only: the renderer reads them,
// and nothing goes back to the game.
std::shared_ptr<const render::deferred::SceneLights> SceneLightsOf(const rendermanager::rendermanagerGlobalState_s& state) {
  const float strength = render::quality::GardenLights();
  const rendermanager::rendermanagerPointLights_s& points = state.pointLights;
  const int32_t count = std::min<int32_t>(state.numPointLights, rendermanager::kGlobalStatePointLights);
  if (strength <= 0.0f && std::none_of(points.type, points.type + count, light::IsLightOfMod)) {
    return nullptr;
  }
  struct Made {
    uint32_t tick = 0;
    float strength = 0.0f;
    std::shared_ptr<const render::deferred::SceneLights> lights;
  };
  static std::mutex* const mutex = new std::mutex();
  static auto* const made = new std::map<const rendermanager::rendermanagerGlobalState_s*, Made>();
  const std::lock_guard lock(*mutex);
  if (made->size() > 64) {
    made->clear();  // states made for a moment (the avatar viewer's) leave their entries behind
  }
  Made& entry = (*made)[&state];
  if (entry.lights && entry.tick == state.tick && entry.strength == strength) {
    return entry.lights;
  }
  auto lights = std::make_shared<render::deferred::SceneLights>();
  for (int32_t i = 0; i < count; ++i) {
    const int32_t type = points.type[i];
    if (points.ref[i] < 0 || points.enabled[i] == 0 || points.radius[i] <= 0.0f || type == kLightTypeSpot || type == kLightTypeProjector) {
      continue;
    }
    if (light::IsLightOfMod(type)) {
      lights->push_back(LightOfMod(points, i));
      continue;
    }
    if (strength <= 0.0f) {
      continue;
    }
    if (!render::quality::CursorLight() && rendermanager::rendermanagerIsCursorLight(points.type[i], points.colour[i])) {
      continue;  // Cursor Light off: the cursor's white pool is left out, its wedges' lights stay
    }
    render::deferred::PointLight light;
    light.position[0] = points.positionAndReach[i].x;
    light.position[1] = points.positionAndReach[i].y;
    light.position[2] = points.positionAndReach[i].z;
    const bool coloured = points.colour[i].x > 0.0f || points.colour[i].y > 0.0f || points.colour[i].z > 0.0f;
    if (!coloured && render::quality::MoonlitNights() > 0.0f) {
      continue;  // the cursor's glow: the game's own pool lights it, and the wedges' lights colour it (Moonlit Nights)
    }
    if (coloured && DefaultLightColour(points.colour[i])) {
      light.reach = points.radius[i] * kLampReach;
      const float lamp = points.intensity[i] * strength * kLampGain;
      for (int c = 0; c < 3; ++c) {
        light.colour[c] = kLampColour[c] * lamp;
      }
      light.night_only = true;
      if (lamp > 0.0f) {
        lights->push_back(light);
      }
      continue;
    }
    light.reach = points.radius[i] * (coloured ? kGardenLightReach : kUncolouredPoolReach);
    const float scale = points.intensity[i] * strength * (coloured ? kGardenLightGain : kUncolouredPoolGain);
    light.colour[0] = (coloured ? points.colour[i].x : kUncolouredPool[0]) * scale;
    light.colour[1] = (coloured ? points.colour[i].y : kUncolouredPool[1]) * scale;
    light.colour[2] = (coloured ? points.colour[i].z : kUncolouredPool[2]) * scale;
    light.glows = coloured;  // the game's own pool already lifts the night round an uncoloured light
    if (std::max({light.colour[0], light.colour[1], light.colour[2]}) > 0.0f) {
      lights->push_back(light);
    }
  }
  entry = {state.tick, strength, std::move(lights)};
  return entry.lights;
}

// Whether a scene graph is the title's logo (aid_model_pinata_misc_frontend_vplogo and the logo props, their one texture
// slot named "pinata_logo_COL"), which the white light test draws as an emitter (render/render_quality.h LightTest).
bool TitleLogo(const dbScenegraph_s& sg) {
  for (int32_t i = 0; i < sg.textureMappingSize; ++i) {
    const char* name = sg.textureMapping[i];
    if (name != nullptr && std::string_view(name).starts_with("pinata_logo")) {
      return true;
    }
  }
  return false;
}

// A scene graph's bounds in its own space, the union of its cull tree's boxes (a centre and the radius of the sphere
// round the union), worked out once for each scene graph; a zero radius when it has none.
void BoundsOf(const dbScenegraph_s& sg, float (&centre)[3], float& radius) {
  struct Sphere {
    float centre[3] = {};
    float radius = 0.0f;
  };
  static std::mutex* const mutex = new std::mutex();
  static auto* const made = new std::map<const dbScenegraph_s*, Sphere>();
  const std::lock_guard lock(*mutex);
  auto found = made->find(&sg);
  if (found == made->end()) {
    float low[3] = {1e30f, 1e30f, 1e30f};
    float high[3] = {-1e30f, -1e30f, -1e30f};
    std::vector<const ndVisGroup_s*> stack;
    if (sg.visRoot != nullptr) {
      stack.push_back(sg.visRoot);
    }
    while (!stack.empty()) {
      const ndVisGroup_s* group = stack.back();
      stack.pop_back();
      if (group->type == kVisAABB) {
        const auto* box = reinterpret_cast<const ndVisGroupAABB_s*>(group);
        const float min[3] = {box->boundsMin.x, box->boundsMin.y, box->boundsMin.z};
        const float max[3] = {box->boundsMax.x, box->boundsMax.y, box->boundsMax.z};
        for (int axis = 0; axis < 3; ++axis) {
          low[axis] = std::min(low[axis], min[axis]);
          high[axis] = std::max(high[axis], max[axis]);
        }
      }
      if (group->sibling != nullptr) {
        stack.push_back(group->sibling);
      }
      if (group->child != nullptr) {
        stack.push_back(group->child);
      }
    }
    Sphere sphere;
    if (low[0] <= high[0]) {
      float extent = 0.0f;
      for (int axis = 0; axis < 3; ++axis) {
        sphere.centre[axis] = (low[axis] + high[axis]) * 0.5f;
        extent += (high[axis] - low[axis]) * (high[axis] - low[axis]);
      }
      sphere.radius = std::sqrt(extent) * 0.5f;
    }
    found = made->emplace(&sg, sphere).first;
  }
  std::copy(std::begin(found->second.centre), std::end(found->second.centre), centre);
  radius = found->second.radius;
}

// The lights the game's draw code gave the next model this thread draws (scenegraphDrawAddLight).
thread_local std::vector<render::deferred::PointLight> tPendingLights;
// Whether the models this thread draws are a pinata's (scenegraphDrawSetPinata).
thread_local bool tPinata = false;
// The avatar the models this thread draws belong to (scenegraphDrawSetInstanceKey).
thread_local uint32_t tInstanceKey = 0;
// Which emissive textures of the models this thread draws are a glow (scenegraphDrawSetGlowRule).
thread_local models::GlowRule tGlowRule = models::GlowRule::kAll;
// Whether the models this thread draws glow in their own colour (scenegraphDrawSetGlow).
thread_local bool tGlow = false;
// The mod's look the models this thread draws wear (scenegraphDrawSetLook).
thread_local models::WornLook tWorn;
// The coats of a mod's material they wear (scenegraphDrawSetCoats).
thread_local models::WornCoats tCoats;

// The instance's share of the improved lighting: the scene's lights, the lights its draw code gave it, and its bounds for
// a glowing model's own light.
void FillImprovedLighting(const rendermanager::rendermanagerGlobalState_s& state, const dbScenegraph_s& sg, models::ModelWork& work) {
  work.scene_lights = SceneLightsOf(state);
  work.pinata = tPinata;
  work.instance_key = tInstanceKey;
  work.glow_rule = tGlowRule;
  work.glows_own_colour = tGlow;
  work.emits_albedo = render::quality::WhiteLightTest() && TitleLogo(sg);
  if (!work.depth_only) {
    work.own_lights = std::move(tPendingLights);
  }
  tPendingLights.clear();
  if (render::quality::EmissiveLights() > 0.0f) {
    BoundsOf(sg, work.bounds_centre, work.bounds_radius);
  }
}

// One of the sun's shadow maps as the instance receives it: the world to the map's texture space, and the depth row of
// the light's matrices, lowered by the bias.
void FillShadowMap(const rendermanager::rendermanagerGlobalState_s& state, uint32_t map, float bias, float (&transform)[4][4], float (&depth)[4]) {
  mlMtx44 texture;
  rendermanager::rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx(&state, map, &texture);
  std::memcpy(transform, &texture, sizeof(transform));
  // The texture space moves x and y only, so its third column is the light's depth.
  for (int row = 0; row < 4; ++row) {
    depth[row] = texture.m[row][2];
  }
  depth[3] -= bias;
}

// A room light's projected texture as a draw binds it, at the frame the texture shows (dbTextureSetTextureNow, without
// moving an animated one on: the game thread does that); empty without one.
render::TextureRef ProjectedTexture(const db::dbTexture_s* texture, const render::Sampling& sampling) {
  if (texture == nullptr) {
    return {};
  }
  const uint32_t frames = std::max<uint32_t>(texture->numFrames, 1);
  return render::TextureRef{texture->renderTexture, static_cast<uint16_t>(texture->currentFrameLoaded % frames), sampling};
}

// A room light's projection: the world to its texture's space, and the two rows of its perspective depth (the depth
// row lowered by the bias, over the w row). Scaling to texture space moves x and y only, so its third and fourth
// columns are the light's clip z and w.
void FillSpotProjection(const mlMtx44& uv, float bias, float (&projection)[4][4], float (&depth)[4], float (&w)[4]) {
  std::memcpy(projection, &uv, sizeof(projection));
  for (int row = 0; row < 4; ++row) {
    depth[row] = uv.m[row][2];
    w[row] = uv.m[row][3];
  }
  depth[3] -= bias;
}

// A room's lights for draw modes 5 and 6, from the captured state as the game's constants take them (pixel semantics
// 10 to 15, 23, 35, 38 and 39, and the samplers scenegraphDrawRender binds): the first two ordered point lights'
// colour times intensity and position with reach; mode 6 the two spots of the dual maps' matrices with the main lights'
// textures; mode 5 the spot of the single map's matrices with the main light's texture, and the second light's gobo
// (when it has a texture) looked up through its orientation from the light source's position.
void FillRoomLights(const rendermanager::rendermanagerGlobalState_s& state, int32_t drawMode, models::ModelRoomLights& room) {
  if (drawMode != kDrawModeSpot && drawMode != kDrawModeDualSpot) {
    return;
  }
  // The rooms draw their spot lights' shadow maps each frame before the tiling (house interior lighting).
  room.shadowed = true;
  const rendermanager::rendermanagerPointLights_s& lights = state.pointLights;
  for (uint32_t i = 0; i < 2; ++i) {
    models::ModelPointLight& light = room.lights[i];
    const bool on = static_cast<int32_t>(i) < state.numPointLights && lights.ref[i] >= 0;
    const float intensity = on ? lights.intensity[i] : 1.0f;
    const ml::mlVec4 colour = on ? lights.colour[i] : ml::mlVec4{1.0f, 1.0f, 1.0f, 1.0f};
    light.colour[0] = colour.x * intensity;
    light.colour[1] = colour.y * intensity;
    light.colour[2] = colour.z * intensity;
    light.colour[3] = intensity;
    std::memcpy(light.position, &lights.positionAndReach[i], sizeof(light.position));
  }
  mlMtx44 uv;
  if (drawMode == kDrawModeDualSpot) {
    room.lighting = models::ModelLighting::kDualSpot;
    rendermanager::rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx(&state, 0, &uv);
    FillSpotProjection(uv, kInnerShadowBias, room.projection[0], room.depth[0], room.depth_w[0]);
    rendermanager::rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx(&state, 1, &uv);
    FillSpotProjection(uv, kOuterShadowBias, room.projection[1], room.depth[1], room.depth_w[1]);
    room.projector[0] = ProjectedTexture(light::lightMainGetPointLightProjectedTexture(light::lightMainGetMainPointLightRef(0)), render::kLinearClamp);
    room.projector[1] = ProjectedTexture(light::lightMainGetPointLightProjectedTexture(light::lightMainGetMainPointLightRef(1)), render::kLinearClamp);
    return;
  }
  room.lighting = models::ModelLighting::kSpot;
  // The second light's cube shadow (job 1): the map is cleared to lit each frame, so a room without one reads it as lit.
  room.cube_shadowed = true;
  prim::render_rendermanagerGlobalStateGetShadowbufferUVTransformMtx(&state, &uv);
  FillSpotProjection(uv, kSingleShadowBias, room.projection[0], room.depth[0], room.depth_w[0]);
  room.projector[0] = ProjectedTexture(light::lightMainGetPointLightProjectedTexture(light::lightMainGetMainPointLightRef(0)), render::kLinearClamp);
  const db::dbTexture_s* const gobo = state.numPointLights > 1 ? light::lightMainGetPointLightProjectedTexture(lights.ref[1]) : nullptr;
  room.second = gobo != nullptr;
  room.gobo_cube = gobo != nullptr && gobo->type == db::kTextureTypeCube;
  room.projector[1] = ProjectedTexture(gobo, render::kLinearWrap);
  // spotcubesecondarymtx: the orientation transposed, its first three rows.
  for (int row = 0; row < 3; ++row) {
    for (int column = 0; column < 4; ++column) {
      room.orientation[row][column] = state.secondaryLightOrientation.m[column][row];
    }
  }
  room.unit_light_position[0] = state.sunPosition.x;
  room.unit_light_position[1] = state.sunPosition.y;
  room.unit_light_position[2] = state.sunPosition.z;
}

// The sun's shadow a draw receives: draw mode 2 both cascades of the dual buffers, draw mode 1 the single buffer (a
// shop's, drawn by its directional shadowing pass), read with the single map's bias.
void FillShadow(const rendermanager::rendermanagerGlobalState_s& state, const scenegraphDrawStaticWorkspace_s& workspace, models::ModelShadow& shadow) {
  if (workspace.drawMode == kDrawModeSingleShadow) {
    shadow.on = true;
    shadow.single = true;
    mlMtx44 uv;
    prim::render_rendermanagerGlobalStateGetShadowbufferUVTransformMtx(&state, &uv);
    std::memcpy(shadow.inner, &uv, sizeof(shadow.inner));
    for (int row = 0; row < 4; ++row) {
      shadow.inner_depth[row] = uv.m[row][2];
    }
    shadow.inner_depth[3] -= kSingleShadowBias;
    return;
  }
  shadow.on = workspace.drawMode == kDrawModeDualShadow;
  if (shadow.on) {
    shadow.fade = workspace.fadeShadowBufferContribution != 0;
    FillShadowMap(state, 0, kInnerShadowBias, shadow.inner, shadow.inner_depth);
    FillShadowMap(state, 1, kOuterShadowBias, shadow.outer, shadow.outer_depth);
  }
}

// A list gathered in a thread's own room moved into one of exactly its size, and the room given back empty for the next:
// no walk grows its lists from nothing, and no record keeps more than it holds.
template <typename T>
void FitTo(std::vector<T>& list, std::vector<T>& room) {
  std::vector<T> exact(std::make_move_iterator(list.begin()), std::make_move_iterator(list.end()));
  list.clear();
  room = std::exchange(list, std::move(exact));
}

}  // namespace

// scenegraphDrawBegin(pass, device) and scenegraphDrawEnd(device): the render state a run of model draws shares, set and
// put back on the console's device. A record carries its whole state, so there is nothing to set.
void scenegraphDrawBegin([[maybe_unused]] uint32_t pass, [[maybe_unused]] gpu::D3DDevice* device) {}
DETIP_NATIVE(sub_82273120, scenegraphDrawBegin);

void scenegraphDrawEnd([[maybe_unused]] gpu::D3DDevice* device) {}
DETIP_NATIVE(sub_822733B8, scenegraphDrawEnd);

// scenegraphDrawRender(sg, inst, pass, device, view): the instance drawn into the pass with the thread's basis, draw
// mode and cull mode, as one record in the command buffer the device records into. Nothing when the model has no
// technique for the draw mode, or outside a render job. The alpha to mask a fading model's draw set on the device is
// taken with it.
void scenegraphDrawRender(const dbScenegraph_s* sg, scenegraphInst_s* inst, uint32_t pass, gpu::D3DDevice* device, const scene::sceneObjDrawView_s* view) {
  render::Renderer* const renderer = render::renderDeviceRenderer();
  if (renderer == nullptr || device == nullptr || device->recording == 0 || view == nullptr || sg->sgRoot == nullptr) {
    return;
  }
  const scenegraphDrawStaticWorkspace_s& workspace = *scenegraphDrawGetWorkspace();
  const int32_t drawMode = workspace.drawMode;
  const int32_t technique = drawMode >= 0 && drawMode < static_cast<int32_t>(kDrawModeCount) ? inst->contextLookup[drawMode] : -1;
  if (technique < 0) {
    return;
  }
  const auto& state = *reinterpret_cast<const rendermanager::rendermanagerGlobalState_s*>(view);
  // The blend shape weights the animations and the game's code wrote, sorted into the instance's units once a tick (the
  // captured state's), as the console did here before the walk: the units are what the vertex buffer nodes draw with.
  scenegraphInstSortBlendshapes(inst, static_cast<int32_t>(state.tick));
  auto work = std::make_shared<models::ModelWork>();
  std::memcpy(work->world, &workspace.basis, sizeof(work->world));
  std::memcpy(work->inv_world, &workspace.invBasis, sizeof(work->inv_world));
  work->palette_base = static_cast<uint32_t>(inst->vsConstBase);
  // The user clip planes the device has on (the cursor ring's), as the device clipped what it drew.
  work->clip_planes_enabled = device->userClipPlanesEnabled & ((1u << models::kModelClipPlanes) - 1);
  for (uint32_t plane = 0; plane < models::kModelClipPlanes; ++plane) {
    std::memcpy(work->clip_planes[plane], &device->userClipPlanes[plane], sizeof(work->clip_planes[plane]));
  }
  work->blended = (pass & (kPassTransparent | kPassTransparentLate)) != 0;
  work->depth_only = drawMode == static_cast<int32_t>(kDrawModeShadow);
  work->worn = work->depth_only ? models::WornLook{} : tWorn;
  work->coats = work->depth_only ? nullptr : tCoats;
  // The stencil, colour writes and depth a caller set on the device for the model (the water container's passes).
  render::renderDeviceModelState(device, state.floatingPointDepth, &work->device_state);
  FillLight(state, *sg, *inst, drawMode, *work);
  FillImprovedLighting(state, *sg, *work);
  FillShadow(state, workspace, work->shadow);
  FillRoomLights(state, drawMode, work->room);
  const uint32_t fade = std::exchange(device->alphaToMask, 0u);  // the caller's dithered fade (glModelDrawWithInvBasisMtx)
  work->faded = fade != 0 && !work->blended && !work->depth_only;
  thread_local std::vector<models::ModelDraw> draw_room;
  thread_local std::vector<float> bone_room;
  work->draws.swap(draw_room);
  work->bones.swap(bone_room);
  Walk walk(*renderer, *sg, *inst, workspace, pass, static_cast<uint32_t>(technique), state.sceneSecs, fade, sg->membraneUnitListSize != 0, static_cast<uint32_t>(state.tick), *work);
  walk.Nodes(sg->sgRoot->child);
  walk.OrderFarFirst();
  FitTo(work->draws, draw_room);
  FitTo(work->bones, bone_room);
  if (!work->draws.empty()) {
    render::renderCommandBufferAdd(device, std::move(work));
  }
}
DETIP_NATIVE(sub_822734A8, scenegraphDrawRender);

void scenegraphDrawAddLight(const float (&position)[3], float reach, const float (&colour)[3], bool night_only) {
  const float strength = render::quality::GardenLights();
  if (strength <= 0.0f || reach <= 0.0f) {
    return;
  }
  render::deferred::PointLight light;
  std::copy_n(position, 3, light.position);
  light.reach = reach;
  for (int c = 0; c < 3; ++c) {
    light.colour[c] = colour[c] * strength;
  }
  light.night_only = night_only;
  tPendingLights.push_back(light);
}

void scenegraphDrawSetPinata(bool pinata) {
  tPinata = pinata;
}

void scenegraphDrawSetInstanceKey(uint32_t key) {
  tInstanceKey = key;
}

void scenegraphDrawSetGlowRule(models::GlowRule rule) {
  tGlowRule = rule;
}

void scenegraphDrawSetLook(models::WornLook worn) {
  tWorn = std::move(worn);
}

models::WornCoats scenegraphDrawSetCoats(models::WornCoats coats) {
  return std::exchange(tCoats, std::move(coats));
}

void scenegraphDrawSetGlow(bool glow) {
  tGlow = glow;
}

// scenegraphDrawFurPhysicsPrepass(sg, inst, pose, basis, device, state) (docs/re/fur.md 6.1): for a furry scene graph
// with the fur physics technique and a root in the prepass, this tick's tip buffers chosen by the captured state's
// toggle (the tick count's lowest bit without a state), the instance posed and its basis set, its blend shapes sorted,
// and the prepass walked into a record of compute work added with the device's records (the console's memexport ran
// in the opaque job's first tile). The tick it ran on is kept: the draws of this tick read the tips. The time blend keeps
// last frame's tips whole while the game's time stands still (normalisedtime.z: the captured step above 0, or without a
// state the active scene's clock running). The view, projection and custom vertex constants the original set are part
// of the records natively.
void scenegraphDrawFurPhysicsPrepass(const dbScenegraph_s* sg, scenegraphInst_s* inst, const anim::animPose_s* pose, const mlMtx44* basis, gpu::D3DDevice* device, const rendermanager::rendermanagerGlobalState_s* state) {
  if ((sg->flags & kScenegraphFlagFur) == 0 || inst->contextLookup[kDrawModeFurPhysics] < 0 || sg->sgRoot == nullptr || (sg->sgRoot->passMask & kPassMaskFur) == 0) {
    return;
  }
  const uint32_t toggle = state != nullptr ? static_cast<uint32_t>(state->toggleIndex) : app::appGetGameTicks() & 1;
  inst->curVertexBufferExportTargetIdx = static_cast<int32_t>(toggle);
  inst->curVertexBufferExportSourceIdx = toggle == 0 ? 1 : 0;
  inst->posePtr = pose != nullptr && pose->noMtxBuffer == 0 ? reinterpret_cast<mlMtx44*>(const_cast<anim::animPose_s*>(pose) + 1) : nullptr;
  if (basis != nullptr) {
    scenegraphDrawSetBasisMtx(basis, nullptr);
  }
  meSetupGlobals(sg);
  const uint32_t tick = state != nullptr ? state->tick : app::appGetGameTicks();
  scenegraphInstSortBlendshapes(inst, static_cast<int32_t>(tick));
  bool running = false;
  if (state != nullptr) {
    running = state->sceneDelta > 0.0f;
  } else if (const app::appScene_s* const scene = app::appSceneGetActiveScene(); scene != nullptr) {
    running = !(app::appSceneGetPauseSecs(scene) > 0.0f) && app::appSceneGetTickSecs(scene) * app::appGetDeltaTick() > 0.0f;
  }
  render::Renderer* const renderer = render::renderDeviceRenderer();
  // With the fur physics option off no prepass is recorded, so the shells stand along their normals (the tips they read
  // were not written this frame), as on a device without compute; the instance's state above moves on the same.
  if (renderer != nullptr && device != nullptr && device->recording != 0 && render::renderDeviceFurPhysics()) {
    auto work = std::make_shared<models::FurPhysicsWork>();
    std::memcpy(work->world, &scenegraphDrawGetWorkspace()->basis, sizeof(work->world));
    work->palette_base = static_cast<uint32_t>(inst->vsConstBase);
    FurPrepassWalk walk(*renderer, *inst, *sg, static_cast<uint32_t>(inst->contextLookup[kDrawModeFurPhysics]), running, *work);
    walk.Nodes(sg->sgRoot->child);
    if (!work->dispatches.empty()) {
      render::renderCommandBufferAdd(device, std::move(work));
    }
  }
  inst->tickOfLastExportUpdate = static_cast<int32_t>(tick);
}
DETIP_NATIVE(sub_82273CF0, scenegraphDrawFurPhysicsPrepass);

// The release of a vertex buffer, geometry or fur geometry node: its meshes and what was worked out of them let go.
void scenegraphDrawNodes_ReleaseMeshes(ndGroup_s* node) {
  render::Renderer* const renderer = render::renderDeviceRenderer();
  Meshes().Release(node, [&](const NodeMesh& mesh) {
    if (renderer != nullptr) {
      renderer->buffers().Release(mesh.buffer);
    }
  });
  Glows().Release(node, [](const auto&) {});
  Tints().Release(node, [](const auto&) {});
}

// The release of an instance: the vertices its membranes moved let go.
void scenegraphDrawInst_ReleaseMovedMeshes(const scenegraphInst_s* inst) {
  Dynamic().Release(inst);
}

}  // namespace detip::native::scenegraph

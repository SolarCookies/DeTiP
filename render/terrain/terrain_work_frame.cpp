// The garden ground's draws recorded on the frame (terrain_work.h), after the old game's terrain_work_frame.cpp: one
// pipeline per draw kind and target formats, the grid and the fins made by the renderer, the garden setup's meshes by
// BufferId, the field textures uploaded when their encoding changed, each draw's textures bound to slots and the
// constants pushed before it.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <map>
#include <span>
#include <vector>

#include "render/deferred/deferred_lighting.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_states.h"
#include "render/frame/frame_textures.h"
#include "render/models/model_buffers.h"
#include "render/raytracing/ray_bounce.h"
#include "render/raytracing/ray_reflections.h"
#include "render/render_log.h"
#include "render/render_quality.h"
#include "render/terrain/ground_surfaces.h"
#include "render/terrain/ground_surfaces_frame.h"
#include "render/terrain/terrain_visible.h"
#include "render/terrain/terrain_work.h"

namespace detip::native::render::terrain {

namespace {

constexpr uint32_t kFinGridVertices = kGridVertices * kGridVertices;  // the index of the first ground edge vertex

// Vertex inputs: the grid's (x, z), a fin vertex, or a garden setup mesh.
enum class Input : uint8_t { kGrid, kFin, kLongGrassMesh, kPerimeterMesh, kWaterMesh, kCount };
enum class KindBlend : uint8_t { kNone, kIce, kAlpha };

// Colour write masks.
constexpr uint8_t kWriteRedBlueAlpha = kWriteRed | kWriteBlue | kWriteAlpha;

// The bindings a kind's shaders read, a bit each: only they take slots, as a draw carries the textures of the draws
// it was built from too (the grass draws start from the ground's).
constexpr uint64_t Reads(std::initializer_list<Binding> bindings) {
  uint64_t bits = 0;
  for (Binding binding : bindings) {
    bits |= 1ull << uint32_t(binding);
  }
  return bits;
}

struct KindDesc {
  Input input;
  KindBlend blend;
  uint8_t write_mask;
  const char* vs;
  const char* ps;
  uint64_t reads;
  // The shells' entry with the improved lighting's point lights (docs/native_deferred.md 11.8), drawn in the deferred
  // renderer's forward step when the frame has them; null for the kinds without one.
  const char* lit_ps = nullptr;
  // The entries that show the mods' packets (render_terrain_surfaces.hlsl): the kind's own, the lit one and the fill of
  // the G-buffer, null for the ones the kind has not; and whose packets they show, a bit for each base
  // (GroundSurfaces::bases).
  uint32_t surface_bases = 0;
  const char* surfaces_ps = nullptr;
  const char* surfaces_lit_ps = nullptr;
  const char* surfaces_gbuffer_ps = nullptr;
  // The vertex entry that goes with them, null for the kind's own.
  const char* surfaces_vs = nullptr;
};

// Bits of GroundSurfaces::bases.
constexpr uint32_t kShortGrass = 1u << 0;
constexpr uint32_t kLongGrass = 1u << 1;
constexpr uint32_t kSand = 1u << 2;
constexpr uint32_t kSnow = 1u << 3;
// Where GroundSurfaces::glowing goes in TerrainConstants::deferred, above the bases.
constexpr uint32_t kGlowingShift = 4;

using B = Binding;

// Each kind's input, blend, colour writes, shaders (docs/re/terrain_draw.md 5, 8 and 9) and the bindings those read
// (shaders/render_terrain.hlsl, its entries and everything they call).
constexpr KindDesc kKinds[] = {
    {Input::kGrid, KindBlend::kNone, kWriteAll, "TerrainGroundVS", "TerrainGroundPS", Reads({B::kFieldA, B::kFieldB, B::kSoilDiffuse, B::kDepthRamp, B::kGrassColour, B::kSoilNormal, B::kScreenMask, B::kParallaxHeight, B::kOcclusion, B::kSandDiffuse, B::kSandNormal, B::kSnowDiffuse, B::kSnowNormal}), nullptr, kShortGrass | kSand | kSnow, "TerrainGroundSurfacesPS", nullptr, "TerrainGroundSurfacesGBufferPS"},
    {Input::kGrid, KindBlend::kIce, kWriteAll, "TerrainIceVS", "TerrainIcePS", Reads({B::kFieldA, B::kFieldB, B::kIceEarth, B::kIceNormal, B::kIceHeight, B::kIceAlpha})},
    {Input::kFin, KindBlend::kNone, kWriteAll, "TerrainLongGrassFinsVS", "TerrainLongGrassFinsPS", Reads({B::kGrassColour, B::kShadowMap0, B::kShadowMap1, B::kFinAlpha}), nullptr, kLongGrass, "TerrainLongGrassFinsSurfacesPS"},
    {Input::kGrid, KindBlend::kNone, kWriteRedBlueAlpha, "TerrainScreenMaskVS", "TerrainScreenMaskPS", Reads({B::kFieldA, B::kShadowMap0, B::kShadowMap1})},
    {Input::kLongGrassMesh, KindBlend::kNone, kWriteAll, "TerrainLongGrassPatchVS", "TerrainLongGrassPatchPS", Reads({B::kGrassColour, B::kShadowMap0, B::kShadowMap1, B::kFinAlpha, B::kPatchTexture}), nullptr, kLongGrass, "TerrainLongGrassPatchSurfacesPS"},
    {Input::kPerimeterMesh, KindBlend::kNone, kWriteAll, "TerrainPerimeterVS", "TerrainPerimeterPS", Reads({B::kSoilDiffuse, B::kGrassColour, B::kSoilNormal, B::kScreenMask, B::kParallaxHeight, B::kOcclusion, B::kPerimeterColour, B::kPerimeterNormal, B::kPerimeterOcclusion, B::kPerimeterHeight})},
    {Input::kPerimeterMesh, KindBlend::kNone, kWriteRedBlueAlpha, "TerrainPerimeterMaskVS", "TerrainPerimeterMaskPS", Reads({B::kShadowMap0, B::kShadowMap1})},
    {Input::kGrid, KindBlend::kAlpha, kWriteAll, "TerrainShellVS", "TerrainShellBasePS", Reads({B::kFieldA, B::kGrassColour, B::kScreenMask, B::kShellTip}), "TerrainShellBaseLitPS", kShortGrass, "TerrainShellBaseSurfacesPS", "TerrainShellBaseSurfacesLitPS", nullptr, "TerrainShellSurfacesVS"},
    {Input::kGrid, KindBlend::kAlpha, kWriteAll, "TerrainShellVS", "TerrainShellPS", Reads({B::kFieldA, B::kGrassColour, B::kScreenMask, B::kShellFur}), "TerrainShellLitPS", kShortGrass, "TerrainShellSurfacesPS", "TerrainShellSurfacesLitPS", nullptr, "TerrainShellSurfacesVS"},
    {Input::kPerimeterMesh, KindBlend::kAlpha, kWriteAll, "TerrainPerimeterShellVS", "TerrainShellBasePS", Reads({B::kGrassColour, B::kScreenMask, B::kShellTip}), "TerrainShellBaseLitPS"},
    {Input::kPerimeterMesh, KindBlend::kAlpha, kWriteAll, "TerrainPerimeterShellVS", "TerrainPerimeterShellPS", Reads({B::kGrassColour, B::kScreenMask, B::kShellFur, B::kShellTip}), "TerrainPerimeterShellLitPS"},
    {Input::kWaterMesh, KindBlend::kNone, kWriteAll, "TerrainWaterVS", "TerrainWaterPS", Reads({B::kWaterBump0, B::kWaterBump1, B::kSceneColour, B::kSceneColourPoint, B::kEnvironmentCube, B::kReflection, B::kSceneDepth})},
};
static_assert(std::size(kKinds) == size_t(DrawKind::kCount));

// The vertex layouts of the inputs (shaders/render_terrain.hlsl), in location order.
void SetVertices(rhi::GraphicsPipelineDesc& desc, Input input) {
  using F = rhi::VertexFormat;
  switch (input) {
    case Input::kGrid: desc.SetVertices(8, {{0, F::kFloat2, 0}}); break;
    case Input::kFin: desc.SetVertices(sizeof(FinVertex), {{0, F::kFloat3, offsetof(FinVertex, position)}, {0, F::kFloat3, offsetof(FinVertex, normal)}, {0, F::kUByte4Norm, offsetof(FinVertex, texcoord0)}, {0, F::kFloat2, offsetof(FinVertex, texcoord1)}}); break;
    case Input::kLongGrassMesh: desc.SetVertices(48, {{0, F::kFloat3, 0}, {0, F::kFloat3, 12}, {0, F::kFloat4, 24}, {0, F::kFloat2, 40}}); break;
    case Input::kPerimeterMesh: desc.SetVertices(80, {{0, F::kFloat3, 0}, {0, F::kFloat3, 12}, {0, F::kFloat3, 24}, {0, F::kFloat3, 36}, {0, F::kFloat, 48}, {0, F::kFloat, 52}, {0, F::kFloat2, 56}, {0, F::kFloat4, 64}}); break;
    default: desc.SetVertices(12, {{0, F::kFloat3, 0}}); break;  // the water
  }
}

// The texture slots of a draw (terrain_work.h kBindingSlots), the same for both stages. A binding without a texture reads
// the null texture, as the console's unset fetches read nothing.
constexpr uint32_t kCubeSlot = kBindingSlots[uint32_t(Binding::kEnvironmentCube)];
constexpr uint32_t kSlots = 16;
constexpr uint32_t kWaterRayAtlasSlot = 8;  // TerrainWaterRayPS: the ray scene's texture array (render_terrain.hlsl)
// The draws with the mods' packets (render_terrain_surfaces.hlsli): their textures after the ground's own thirteen.
constexpr uint32_t kSurfaceMapsSlot = 13;
constexpr uint32_t kSurfaceLooksSlot = 14;
constexpr uint32_t kSurfacePicturesSlot = 15;
// The vertex stage reads the field textures, the first slots of a draw's, and no other: the shadow maps and the scene's
// pictures are drawn targets, which a vertex shader would have to wait for (rhi::kUsageVertexSampled). With a kind's
// surfaces_vs the maps come after them, then the game's grass picture.
constexpr uint32_t kVertexFieldSlots = 2;
constexpr uint32_t kVertexSurfaceMapsSlot = 2;
constexpr uint32_t kVertexGrassColourSlot = 3;
constexpr uint32_t kVertexSurfaceSlots = 4;
static_assert(kBindingSlots[uint32_t(Binding::kFieldA)] < kVertexFieldSlots && kBindingSlots[uint32_t(Binding::kFieldB)] < kVertexFieldSlots);

// Whether no kind of draw reads two bindings of one slot, or, where it can show the mods' packets, one in their slots.
constexpr bool SlotsAreApart() {
  for (const KindDesc& kind : kKinds) {
    uint32_t taken = kind.surface_bases != 0 ? 1u << kSurfaceMapsSlot | 1u << kSurfaceLooksSlot | 1u << kSurfacePicturesSlot : 0;
    for (uint32_t i = 0; i < kBindingCount; ++i) {
      if ((kind.reads >> i & 1) == 0) {
        continue;
      }
      const uint32_t bit = 1u << kBindingSlots[i];
      if ((taken & bit) != 0) {
        return false;
      }
      taken |= bit;
    }
  }
  return true;
}
static_assert(SlotsAreApart(), "two bindings of a draw share a slot (terrain_work.h kBindingSlots)");

// Which of a kind's shaders a draw takes.
enum class Entry : uint8_t {
  kOwn,              // KindDesc::ps
  kLit,              // KindDesc::lit_ps, with the point lights
  kGBuffer,          // the fill of the deferred renderer's G-buffer
  kWaterRay,         // the water's ray traced reflections
  kSurfaces,         // KindDesc::surfaces_ps, with the mods' packets
  kSurfacesLit,      // KindDesc::surfaces_lit_ps
  kSurfacesGBuffer,  // KindDesc::surfaces_gbuffer_ps
};
constexpr bool FillsTheGBuffer(Entry entry) { return entry == Entry::kGBuffer || entry == Entry::kSurfacesGBuffer; }
constexpr bool ShowsTheSurfaces(Entry entry) { return entry == Entry::kSurfaces || entry == Entry::kSurfacesLit || entry == Entry::kSurfacesGBuffer; }

// The grid the ground's vertex shaders take instead of the console's tessellated patches: one vertex per field texel at
// the patch corner positions, X(i) = i * width / 128 - width / 2, two triangles a cell.
void BuildGrid(float width, std::vector<float>& positions, std::vector<uint32_t>& list) {
  for (uint32_t z = 0; z < kGridVertices; ++z) {
    for (uint32_t x = 0; x < kGridVertices; ++x) {
      positions.push_back(float(x) * width / float(kGridCells) - width * 0.5f);
      positions.push_back(float(z) * width / float(kGridCells) - width * 0.5f);
    }
  }
  for (uint32_t z = 0; z < kGridCells; ++z) {
    for (uint32_t x = 0; x < kGridCells; ++x) {
      const uint32_t v = z * kGridVertices + x;
      list.insert(list.end(), {v, v + kGridVertices, v + 1, v + 1, v + kGridVertices, v + kGridVertices + 1});
    }
  }
}

// The grid's triangles a grass shell can show (TerrainShellVS), in BuildGrid's order. A shell vertex whose grass is 0 is
// killed, and the console removes a triangle whose three vertices are all killed before it is drawn
// (docs/re/terrain_draw.md 8.7); drawn whole and discarded pixel by pixel instead, such triangles cost as much as grass.
// A vertex's grass is field A's grass length (byte 2 of a texel) filtered at it and at its +X and +Z neighbours: grid
// vertex i reads at texel i * 129 / 128 - 0.5, so those three fetches read texels floor to floor + 2 on each axis. A
// vertex counts as killed only when none of those, and one more each side for rounding, has grass; any triangle the GPU
// could keep is kept, so the shells draw the same pixels.
std::vector<uint32_t> BuildShellGrid(const FieldImages& images) {
  constexpr int32_t kTexels = int32_t(kGridVertices);
  // grassy[z + 1][x + 1]: how many texels with grass lie in rows 0..z and columns 0..x (a summed area table).
  std::vector<uint32_t> grassy(size_t(kTexels + 1) * (kTexels + 1), 0);
  const auto at = [&grassy](int32_t x, int32_t z) -> uint32_t& { return grassy[size_t(z) * (kTexels + 1) + size_t(x)]; };
  for (int32_t z = 0; z < kTexels; ++z) {
    for (int32_t x = 0; x < kTexels; ++x) {
      const uint32_t has = images.a[(size_t(z) * kTexels + size_t(x)) * 4 + 2] != 0 ? 1 : 0;
      at(x + 1, z + 1) = has + at(x, z + 1) + at(x + 1, z) - at(x, z);
    }
  }
  const auto first = [](int32_t i) { return std::clamp(int32_t(std::floor(double(i) * 129.0 / 128.0 - 0.5)) - 1, 0, kTexels - 1); };
  const auto last = [](int32_t i) { return std::clamp(int32_t(std::floor(double(i) * 129.0 / 128.0 - 0.5)) + 3, 0, kTexels - 1); };
  std::vector<uint8_t> killed(size_t(kTexels) * kTexels);
  for (int32_t z = 0; z < kTexels; ++z) {
    for (int32_t x = 0; x < kTexels; ++x) {
      const int32_t x0 = first(x), x1 = last(x) + 1, z0 = first(z), z1 = last(z) + 1;
      killed[size_t(z) * kTexels + size_t(x)] = at(x1, z1) - at(x0, z1) - at(x1, z0) + at(x0, z0) == 0 ? 1 : 0;
    }
  }
  std::vector<uint32_t> list;
  for (uint32_t z = 0; z < kGridCells; ++z) {
    for (uint32_t x = 0; x < kGridCells; ++x) {
      const uint32_t v = z * kGridVertices + x;
      const auto keep = [&killed](uint32_t a, uint32_t b, uint32_t c) { return !(killed[a] && killed[b] && killed[c]); };
      if (keep(v, v + kGridVertices, v + 1)) {
        list.insert(list.end(), {v, v + kGridVertices, v + 1});
      }
      if (keep(v + 1, v + kGridVertices, v + kGridVertices + 1)) {
        list.insert(list.end(), {v + 1, v + kGridVertices, v + kGridVertices + 1});
      }
    }
  }
  return list;
}

// The grid's triangles the ice overlay can change (TerrainIcePS), in BuildGrid's order. The ice's alpha, how much of
// the ground below stays, is 1 - snow plus terms that are never negative, so where field B's snow (byte 1 of a texel)
// is 0 under all five of its taps the ground stays as it was: the main target is 8 bit, so the blend keeps it exactly,
// and the ice's depth is the ground's own (both draw GroundVertexStage). A cell is left out only when no texel its
// pixels' taps could read has snow: a cell spans field texels i * 129 / 128 - 0.5 to (i + 1) * 129 / 128 - 0.5, the taps
// reach one texel further each way, and one more each side covers rounding; field B wraps for the ice, so both the
// wrapped and the clamped texel count past an edge.
std::vector<uint32_t> BuildIceGrid(const FieldImages& images) {
  constexpr int32_t kTexels = int32_t(kGridVertices);
  std::vector<uint8_t> snowy(size_t(kTexels) * kTexels);
  for (size_t i = 0; i < snowy.size(); ++i) {
    snowy[i] = images.b[i * 4 + 1] != 0 ? 1 : 0;
  }
  const auto texels = [](uint32_t cell) {
    const int32_t first = int32_t(std::floor(double(cell) * 129.0 / 128.0 - 0.5)) - 2;
    const int32_t last = int32_t(std::floor(double(cell + 1) * 129.0 / 128.0 - 0.5)) + 3;
    std::vector<int32_t> list;
    for (int32_t t = first; t <= last; ++t) {
      list.push_back((t % kTexels + kTexels) % kTexels);
      list.push_back(std::clamp(t, 0, kTexels - 1));
    }
    return list;
  };
  std::vector<std::vector<int32_t>> reach(kGridCells);
  for (uint32_t cell = 0; cell < kGridCells; ++cell) {
    reach[cell] = texels(cell);
  }
  std::vector<uint32_t> list;
  for (uint32_t z = 0; z < kGridCells; ++z) {
    for (uint32_t x = 0; x < kGridCells; ++x) {
      bool snow = false;
      for (int32_t tz : reach[z]) {
        for (int32_t tx : reach[x]) {
          snow = snow || snowy[size_t(tz) * kTexels + size_t(tx)] != 0;
        }
      }
      if (snow) {
        const uint32_t v = z * kGridVertices + x;
        list.insert(list.end(), {v, v + kGridVertices, v + 1, v + 1, v + kGridVertices, v + kGridVertices + 1});
      }
    }
  }
  return list;
}

// The fins along X (`along_x`) or along Z of a fin mesh, in the console's order: a quad between each two neighbours, from
// their top edges to their ground edges. A quad whose two vertices have no long grass is left out: its top edge lies on its
// ground edge (TerrainLongGrassFinsVS raises and sways it by the grass), so it covers nothing.
std::vector<uint32_t> BuildFinIndices(const FinMesh& mesh, bool along_x) {
  std::vector<uint32_t> list;
  const uint32_t step = along_x ? 1 : kGridVertices;
  const auto has_grass = [&mesh](uint32_t v) { return mesh.vertices[v].texcoord0[2] != 0; };
  for (uint32_t r = 0; r < kGridVertices; ++r) {
    for (uint32_t j = 0; j < kGridCells; ++j) {
      const uint32_t v = along_x ? kGridVertices * r + j : r + kGridVertices * j;
      if (has_grass(v) || has_grass(v + step)) {
        const uint32_t ground = kFinGridVertices + v;
        list.insert(list.end(), {v, ground, ground + step, v, ground + step, v + step});
      }
    }
  }
  return list;
}

// The ground's GPU objects on the frame's device, kept in the frame's cache. Render thread only.
class FrameTerrainResources {
 public:
  bool Init(const frame::FrameContext& context) {
    if (device_ == context.device) {
      return !failed_;
    }
    *this = {};
    device_ = context.device;
    bool ready = true;
    for (size_t kind = 0; kind < std::size(kKinds); ++kind) {
      vs_[kind] = device_->GetShader(rhi::Stage::kVertex, kKinds[kind].vs);
      ps_[kind] = device_->GetShader(rhi::Stage::kFragment, kKinds[kind].ps);
      ready = ready && vs_[kind] && ps_[kind];
    }
    if (!ready) {
      LogError("terrain: the ground's shaders could not be made");
      failed_ = true;
    }
    // None: the ground (or the perimeter meshes) draw forward.
    ground_gbuffer_ps_ = device_->GetShader(rhi::Stage::kFragment, "TerrainGroundGBufferPS");
    perimeter_gbuffer_ps_ = device_->GetShader(rhi::Stage::kFragment, "TerrainPerimeterGBufferPS");
    return !failed_;
  }

  // Whether a kind has its entry with the point lights on this device (made at its first ask).
  bool HasLit(DrawKind kind) {
    const char* name = kKinds[size_t(kind)].lit_ps;
    if (name == nullptr) {
      return false;
    }
    if (!lit_tried_[size_t(kind)]) {
      lit_tried_[size_t(kind)] = true;
      lit_ps_[size_t(kind)] = device_->GetShader(rhi::Stage::kFragment, name);
    }
    return lit_ps_[size_t(kind)] != nullptr;
  }

  // Whether the water has its ray traced entry on this device (TerrainWaterRayPS, made at its first ask: a device with
  // ray queries alone has it, docs/native_sdl_raytracing.md 16).
  bool HasWaterRay() {
    if (!water_ray_tried_) {
      water_ray_tried_ = true;
      water_ray_ps_ = device_->GetShader(rhi::Stage::kFragment, "TerrainWaterRayPS");
    }
    return water_ray_ps_ != nullptr;
  }

  // Whether a kind has an entry with the mods' packets on this device: `entry` one of kSurfaces, kSurfacesLit and
  // kSurfacesGBuffer (made at its first ask).
  bool HasSurfaces(DrawKind kind, Entry entry) {
    SurfaceShader& shader = surface_shaders_[size_t(kind)][SurfaceEntryIndex(entry)];
    if (!shader.tried) {
      const KindDesc& k = kKinds[size_t(kind)];
      const char* const name = entry == Entry::kSurfacesLit ? k.surfaces_lit_ps : entry == Entry::kSurfacesGBuffer ? k.surfaces_gbuffer_ps : k.surfaces_ps;
      shader = {.tried = true, .vs = k.surfaces_vs != nullptr ? device_->GetShader(rhi::Stage::kVertex, k.surfaces_vs) : vs_[size_t(kind)], .ps = name != nullptr ? device_->GetShader(rhi::Stage::kFragment, name) : nullptr};
    }
    return shader.vs != nullptr && shader.ps != nullptr;
  }
  GroundSurfaceTextures& surface_textures() { return surface_textures_; }

  // Whether the ground has its deferred G-buffer fill.
  bool ground_gbuffer() const { return ground_gbuffer_ps_ != nullptr; }

  // Whether a draw kind is filled into the deferred renderer's G-buffer: the ground colour and the perimeter meshes'
  // colour, the ground's opaque surfaces lit by the ground's own light.
  bool FillsGBuffer(DrawKind kind) const { return GBufferShader(kind) != nullptr; }

  // The pipeline of a kind's entry for the bound targets; the G-buffer fills write every target. The draws inherit the
  // pass' depth state: test and write on, GREATER_EQUAL on the reversed depth of the main scene and the screen mask.
  // Every kind draws both faces: the console culled the ground's back faces and the perimeter meshes', which face the
  // camera from above.
  // Null while a pipeline worker makes it (*pending set), the draw left out of the frame (rhi.h, RequestPipeline).
  // `always` hands it to a worker even where draws wait for theirs.
  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, DrawKind kind, Entry entry, bool* pending = nullptr, bool always = false) {
    const KindDesc& k = kKinds[size_t(kind)];
    const bool gbuffer = FillsTheGBuffer(entry);
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    SetVertices(desc, k.input);
    desc.vertex = VertexShader(kind, entry);
    desc.fragment = FragmentShader(kind, entry);
    for (uint32_t i = 0; gbuffer && i < desc.colour_count; ++i) {
      desc.blend[i].write_mask = kWriteAll;
    }
    for (uint32_t i = 0; !gbuffer && i < desc.colour_count; ++i) {
      rhi::BlendTarget& b = desc.blend[i];
      if (k.blend != KindBlend::kNone) {
        // The ice: its alpha is how much of the ground below stays. The shells: ordinary alpha blending. The alpha
        // channel keeps the garden's ONE / ONE the shells inherit, which leaves the scene's alpha at 1 under the grass.
        const bool ice = k.blend == KindBlend::kIce;
        b = frame::AlphaBlendTarget();
        b.src = ice ? rhi::BlendFactor::kInvSrcAlpha : rhi::BlendFactor::kSrcAlpha;
        b.dst = ice ? rhi::BlendFactor::kSrcAlpha : rhi::BlendFactor::kInvSrcAlpha;
      }
      b.write_mask = i == 0 ? k.write_mask : 0;
    }
    const bool depth = desc.depth_format != rhi::Format::kUnknown;
    desc.depth_stencil.depth_test = depth;
    desc.depth_stencil.depth_write = depth;
    desc.depth_stencil.depth_compare = rhi::Compare::kGreaterEqual;
    bool waiting = false;
    const rhi::GraphicsPipeline* pipeline = device_->RequestPipeline(desc, &waiting, always);
    if (pending) {
      *pending = waiting;
    }
    if (!pipeline && !waiting) {
      LogError("terrain: a pipeline (kind {}) could not be made", int(kind));
    }
    return pipeline;
  }

  // The part of an index list a draw's view shows.
  struct VisibleIndices {
    const rhi::Buffer* indices = nullptr;
    std::vector<IndexRange> ranges;
  };

  // The grid as a kind of draw draws it over a field: whole for the ground and the screen mask, for the grass shells and
  // the ice without the triangles that show nothing (BuildShellGrid, BuildIceGrid); of it what the view shows. Null when
  // the vertices could not be made.
  rhi::Buffer* Grid(const frame::FrameContext& context, float width, const FieldImages& images, DrawKind kind, const float (&view_projection)[4][4], VisibleIndices* visible) {
    if (!grid_vertices_ || grid_width_ != width) {
      std::vector<float> positions;
      grid_list_.clear();
      BuildGrid(width, positions, grid_list_);
      grid_vertices_ = Make(context, rhi::BytesOf(positions), "terrain grid");
      grid_width_ = width;
      grids_ = {};
      shown_.clear();
    }
    GridLists& lists = ListsOf(context, images);
    const bool shells = kind == DrawKind::kShellBase || kind == DrawKind::kShell;
    CulledList& list = kind == DrawKind::kIce ? lists.ice : shells ? lists.shells : lists.ground;
    if (list.serial != images.serial) {
      Fill(context, list, kind == DrawKind::kIce ? BuildIceGrid(images) : shells ? BuildShellGrid(images) : grid_list_, lists.bounds, images.serial);
    }
    *visible = Show(context, list, view_projection);
    return grid_vertices_.get();
  }

  // The fin vertices, uploaded into their one buffer when the game's fins changed (the upload reaches the GPU after the
  // frames before have drawn with the old ones), and what the view shows of the fins along X and of those along Z.
  rhi::Buffer* Fins(const frame::FrameContext& context, const FinMesh& mesh, const float (&view_projection)[4][4], std::array<VisibleIndices, 2>* visible) {
    if (mesh.vertices.size() != size_t(kFinGridVertices) * 2) {
      return nullptr;
    }
    if (!fin_vertices_ || fin_serial_ != mesh.serial) {
      if (!fin_vertices_) {
        fin_vertices_ = Make(context, rhi::BytesOf(mesh.vertices), "terrain fins");
      } else {
        context.commands->UploadBuffer(fin_vertices_.get(), 0, rhi::BytesOf(mesh.vertices));
      }
      const std::vector<Bounds> bounds = FinBounds(mesh);
      Fill(context, fin_lists_[0], BuildFinIndices(mesh, true), bounds, mesh.serial);
      Fill(context, fin_lists_[1], BuildFinIndices(mesh, false), bounds, mesh.serial);
      fin_serial_ = mesh.serial;
    }
    for (size_t i = 0; i < fin_lists_.size(); ++i) {
      (*visible)[i] = Show(context, fin_lists_[i], view_projection);
    }
    return fin_vertices_.get();
  }

  // The field textures of the record's encoding. Uploads reach the GPU ahead of the frame's draws, so each encoding is
  // a pair of textures of its own: a frame whose records carry two encodings (the screen mask's, a tick ahead, and the
  // scene's) draws each with its own; a new encoding goes into the pair the frame does not use.
  bool Fields(const frame::FrameContext& context, const FieldImages& images, const rhi::Texture** a, const rhi::Texture** b) {
    FieldPair* pair = nullptr;
    for (FieldPair& candidate : fields_) {
      if (candidate.a && candidate.serial == images.serial) {
        pair = &candidate;
      }
    }
    if (!pair) {
      pair = fields_[0].used_frame == context.frame ? &fields_[1] : &fields_[0];
      if (!pair->a) {
        rhi::TextureDesc desc;
        desc.width = kGridVertices;
        desc.height = kGridVertices;
        desc.format = rhi::Format::kRGBA8;
        desc.name = "terrain field";
        pair->a = device_->CreateTexture(desc);
        pair->b = device_->CreateTexture(desc);
        if (!pair->a || !pair->b) {
          *pair = {};
          return false;
        }
      }
      context.commands->UploadTexture({pair->a.get()}, images.a);
      context.commands->UploadTexture({pair->b.get()}, images.b);
      pair->serial = images.serial;
    }
    pair->used_frame = context.frame;
    *a = pair->a.get();
    *b = pair->b.get();
    return true;
  }

 private:
  // A kind's entries with the mods' packets, each made at its first ask: a device may lack the lit ones.
  struct SurfaceShader {
    bool tried = false;
    const rhi::Shader* vs = nullptr;
    const rhi::Shader* ps = nullptr;
  };
  using SurfaceShaders = std::array<SurfaceShader, 3>;

  // Where an entry with the mods' packets stands in a kind's SurfaceShaders.
  static constexpr size_t SurfaceEntryIndex(Entry entry) { return size_t(entry) - size_t(Entry::kSurfaces); }

  const rhi::Shader* VertexShader(DrawKind kind, Entry entry) const { return ShowsTheSurfaces(entry) ? surface_shaders_[size_t(kind)][SurfaceEntryIndex(entry)].vs : vs_[size_t(kind)]; }

  const rhi::Shader* FragmentShader(DrawKind kind, Entry entry) const {
    switch (entry) {
      case Entry::kLit: return lit_ps_[size_t(kind)];
      case Entry::kGBuffer: return GBufferShader(kind);
      case Entry::kWaterRay: return water_ray_ps_;
      case Entry::kSurfaces:
      case Entry::kSurfacesLit:
      case Entry::kSurfacesGBuffer: return surface_shaders_[size_t(kind)][SurfaceEntryIndex(entry)].ps;
      default: return ps_[size_t(kind)];
    }
  }

  const rhi::Shader* GBufferShader(DrawKind kind) const {
    switch (kind) {
      case DrawKind::kGround: return ground_gbuffer_ps_;
      case DrawKind::kPerimeter: return ground_gbuffer_ps_ ? perimeter_gbuffer_ps_ : nullptr;
      default: return nullptr;
    }
  }

  struct FieldPair {
    rhi::TexturePtr a, b;
    uint64_t serial = 0;
    uint64_t used_frame = ~0ull;  // the frame that drew with it last
  };

  // An index list in its buffer, with its runs, and the field or the fins it was made from.
  struct CulledList {
    uint64_t serial = ~0ull;
    rhi::BufferPtr indices;
    IndexRuns runs;
  };

  // The grid's lists over a field, each made at its first draw. A frame whose records carry two encodings of the field
  // (Fields) draws each with its own.
  struct GridLists {
    uint64_t serial = ~0ull;
    uint64_t used_frame = ~0ull;  // the frame that drew with them last
    std::vector<Bounds> bounds;
    CulledList ground, shells, ice;
  };

  GridLists& ListsOf(const frame::FrameContext& context, const FieldImages& images) {
    auto lists = std::ranges::find(grids_, images.serial, &GridLists::serial);
    if (lists == grids_.end()) {
      lists = grids_.begin() + (grids_[0].used_frame == context.frame ? 1 : 0);
      lists->serial = images.serial;
      lists->bounds = GridBounds(images, grid_width_);
    }
    lists->used_frame = context.frame;
    return *lists;
  }

  // Makes a list again, into the buffer it had where that is large enough (the upload reaches the GPU after the frames
  // before have drawn with the old one).
  void Fill(const frame::FrameContext& context, CulledList& list, const std::vector<uint32_t>& indices, std::span<const Bounds> bounds, uint64_t serial) {
    const std::vector<uint16_t> narrow(indices.begin(), indices.end());  // the grid and the fins have fewer than 65,536 vertices
    const std::span<const uint8_t> bytes = rhi::BytesOf(narrow);
    if (!list.indices || list.indices->desc.size < bytes.size()) {
      list.indices = bytes.empty() ? nullptr : device_->CreateBuffer({bytes.size(), rhi::kUsageIndex, "terrain indices"});
    }
    if (list.indices) {
      context.commands->UploadBuffer(list.indices.get(), 0, bytes);
    }
    list.runs = list.indices ? IndexRuns(indices, bounds) : IndexRuns();
    list.serial = serial;
  }

  // What a view shows of a list, worked out once for the draws that share both: the shells' layers.
  const VisibleIndices& Show(const frame::FrameContext& context, const CulledList& list, const float (&view_projection)[4][4]) {
    if (shown_frame_ != context.frame) {
      shown_.clear();
      shown_frame_ = context.frame;
    }
    for (const Shown& shown : shown_) {
      if (shown.list == &list && shown.serial == list.serial && std::memcmp(shown.view_projection, view_projection, sizeof(shown.view_projection)) == 0) {
        return shown.visible;
      }
    }
    Shown& shown = shown_.emplace_back(Shown{.list = &list, .serial = list.serial, .visible = {list.indices.get(), list.runs.Visible(view_projection)}});
    std::memcpy(shown.view_projection, view_projection, sizeof(shown.view_projection));
    return shown.visible;
  }

  rhi::BufferPtr Make(const frame::FrameContext& context, std::span<const uint8_t> bytes, const char* name) {
    rhi::BufferPtr buffer = device_->CreateBuffer({bytes.size(), rhi::kUsageVertex, name});
    if (buffer) {
      context.commands->UploadBuffer(buffer.get(), 0, bytes);
    }
    return buffer;
  }

  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  std::array<const rhi::Shader*, size_t(DrawKind::kCount)> vs_{}, ps_{};
  std::array<const rhi::Shader*, size_t(DrawKind::kCount)> lit_ps_{};
  std::array<bool, size_t(DrawKind::kCount)> lit_tried_{};
  const rhi::Shader* ground_gbuffer_ps_ = nullptr;
  const rhi::Shader* perimeter_gbuffer_ps_ = nullptr;
  const rhi::Shader* water_ray_ps_ = nullptr;
  bool water_ray_tried_ = false;
  std::array<SurfaceShaders, size_t(DrawKind::kCount)> surface_shaders_{};
  GroundSurfaceTextures surface_textures_;
  rhi::BufferPtr grid_vertices_;
  float grid_width_ = 0.0f;
  std::vector<uint32_t> grid_list_;  // the whole grid's triangles (BuildGrid)
  std::array<GridLists, 2> grids_;
  rhi::BufferPtr fin_vertices_;
  uint64_t fin_serial_ = ~0ull;
  std::array<CulledList, 2> fin_lists_;  // along X, along Z
  // What the frame's views show of the lists (Show).
  struct Shown {
    const CulledList* list = nullptr;
    uint64_t serial = 0;
    float view_projection[4][4] = {};
    VisibleIndices visible;
  };
  std::vector<Shown> shown_;
  uint64_t shown_frame_ = ~0ull;
  std::array<FieldPair, 2> fields_;
};

// A draw's textures in their slots, the border mode of each in its constants.
class DrawSlots {
 public:
  explicit DrawSlots(const frame::FrameBindings& bindings) {
    slots_.fill(bindings.Empty());
    slots_[kCubeSlot] = bindings.Empty(TextureKind::kCube);
  }

  void Bind(TerrainConstants& c, Binding binding, const rhi::TextureBinding& texture, uint32_t border) {
    slots_[kBindingSlots[uint32_t(binding)]] = texture;
    c.Border(binding) = border;
  }

  // A texture of the shader's own in a slot no binding of the draw takes.
  void Fix(uint32_t slot, const rhi::TextureBinding& texture) { slots_[slot] = texture; }

  const std::array<rhi::TextureBinding, kSlots>& slots() const { return slots_; }

 private:
  std::array<rhi::TextureBinding, kSlots> slots_;
};

// The ground's lighting as a row of the deferred renderer's light table: its own sun, second light and ambient, and the
// camera its specular is seen from (its shadow is the screen mask's, which its fill keeps).
deferred::LightRow GroundRow(const TerrainDraw& draw) {
  const TerrainConstants& c = draw.constants;
  deferred::LightRow row;
  std::copy_n(c.sun_direction, 3, row.sun_direction);
  std::copy_n(c.sun_colour, 3, row.sun_colour);
  std::copy_n(c.extra_colour, 3, row.extra_colour);
  std::copy_n(c.extra_direction, 3, row.extra_direction);
  std::copy_n(c.ambient, 3, row.ambient);
  std::copy_n(c.camera_position, 3, row.camera_position);
  row.shadow[2] = uint32_t(deferred::LightKind::kGround);
  return row;
}

// A ground colour or perimeter colour draw's row of the frame's light table, when it is filled into the G-buffer: -1
// for the other kinds, when the kind has no fill or the frame's rows are all taken. The fill and the forward step after
// the lighting ask alike. The perimeter meshes are lit as the ground (TerrainPerimeterPS), so they share its row.
int32_t FillRow(const FrameTerrainResources& r, const TerrainDraw& draw, deferred::LightTable& lights) {
  return r.FillsGBuffer(draw.kind) ? lights.Find(GroundRow(draw)) : -1;
}

// What every draw of a record shares on the frame: the field textures and whether the pass's depth is reversed.
struct RecordState {
  const rhi::Texture* field_a = nullptr;
  const rhi::Texture* field_b = nullptr;
  bool reversed = false;
};

// Whether a kind of draw shows something of these mods' packets. The ground shows the light the long grass throws on it,
// though none of its colour.
bool ShowsSurfaces(const KindDesc& kind, const GroundSurfaces& surfaces) {
  const uint32_t glows = kind.surfaces_gbuffer_ps != nullptr ? surfaces.glowing : 0;
  return ((surfaces.bases & kind.surface_bases) | glows) != 0;
}

// A draw with the mods' packets: its pipeline and textures, when the record has some that the draw's kind shows. Null for
// the kind's own entry: none are there, the device lacks the shader or a texture, or a worker still makes the pipeline (the
// draw then shows the game's own for those frames rather than being left out).
const rhi::GraphicsPipeline* SurfacesPipeline(const TerrainWork& work, const frame::FrameContext& context, FrameTerrainResources& r, const TerrainDraw& draw, Entry entry, GroundSurfaceTextures::Views* textures) {
  if (work.surfaces == nullptr || !ShowsSurfaces(kKinds[size_t(draw.kind)], *work.surfaces) || !r.HasSurfaces(draw.kind, entry) || !r.surface_textures().Prepare(context, *work.surfaces, textures)) {
    return nullptr;
  }
  bool pending = false;
  return r.Pipeline(context, draw.kind, entry, &pending);
}

// One draw on the pass's targets, or the ground's fill into the G-buffer with its light row (`row` 0 or more).
void RecordDraw(const TerrainWork& work, frame::FrameContext& context, FrameTerrainResources& r, const RecordState& state, const TerrainDraw& draw, int32_t row) {
  rhi::CommandList* commands = context.commands;
  const frame::FrameBindings& bindings = *context.bindings;
  const KindDesc& k = kKinds[size_t(draw.kind)];
  // The shells in the deferred renderer's forward step take the improved lighting's point lights when the frame has them,
  // and the ray traced bounce when it ran this frame (docs/native_sdl_raytracing.md 14; the renderer hands the point
  // lights over then too).
  const bool lit = row < 0 && context.point_lights != nullptr && r.HasLit(draw.kind);
  const raytracing::FrameBounce* bounce = lit && context.deferred_remainder ? &raytracing::FrameBounceOf(context) : nullptr;
  if (bounce != nullptr && bounce->probes == nullptr) {
    bounce = nullptr;
  }
  // The water with Ray Traced Reflections (docs/native_sdl_raytracing.md 16): while a worker makes its pipeline, the
  // water goes with its screen space trace for those frames rather than being left out.
  const raytracing::FrameReflections& reflections = raytracing::FrameReflectionsOf(context);
  bool traced = row < 0 && draw.kind == DrawKind::kWater && reflections.water() && r.HasWaterRay();
  const rhi::GraphicsPipeline* pipeline = nullptr;
  if (traced) {
    bool pending = false;
    pipeline = r.Pipeline(context, draw.kind, Entry::kWaterRay, &pending);
    traced = pipeline != nullptr;
  }
  GroundSurfaceTextures::Views surfaces;
  bool with_surfaces = false;
  if (!pipeline) {
    pipeline = SurfacesPipeline(work, context, r, draw, row >= 0 ? Entry::kSurfacesGBuffer : lit ? Entry::kSurfacesLit : Entry::kSurfaces, &surfaces);
    with_surfaces = pipeline != nullptr;
  }
  if (!pipeline) {
    pipeline = r.Pipeline(context, draw.kind, row >= 0 ? Entry::kGBuffer : lit ? Entry::kLit : Entry::kOwn);
  }
  if (!pipeline) {
    return;
  }
  // The geometry: what the view shows of the grid or of the fins along X, then along Z, or a mesh.
  using VisibleIndices = FrameTerrainResources::VisibleIndices;
  rhi::Buffer* vertices = nullptr;
  std::array<VisibleIndices, 2> lists{};
  rhi::IndexFormat index_format = rhi::IndexFormat::k16;
  switch (k.input) {
    case Input::kGrid: vertices = r.Grid(context, work.width, *work.fields, draw.kind, draw.constants.view_projection, &lists[0]); break;
    case Input::kFin: vertices = work.fins ? r.Fins(context, *work.fins, draw.constants.view_projection, &lists) : nullptr; break;
    default:
      vertices = context.buffers->Get(draw.mesh.vertices);
      lists[0] = {context.buffers->Get(draw.mesh.indices), {{0, draw.mesh.index_count}}};
      index_format = rhi::IndexFormat::k32;
      break;
  }
  if (!vertices || std::ranges::none_of(lists, [](const VisibleIndices& list) { return list.indices != nullptr && !list.ranges.empty(); })) {
    return;
  }
  TerrainConstants c = draw.constants;
  if (quality::WhiteLightTest()) {
    // The white light test (render/render_quality.h): every light of the game off.
    std::fill_n(c.ambient, 3, 0.0f);
    std::fill_n(c.sun_colour, 3, 0.0f);
    std::fill_n(c.extra_colour, 3, 0.0f);
  }
  DrawSlots slots(bindings);
  const auto reads = [&k](Binding b) { return (k.reads >> uint32_t(b) & 1) != 0; };
  if (reads(Binding::kFieldA)) {
    slots.Bind(c, Binding::kFieldA, {state.field_a, bindings.Sampler(kLinearClamp)}, 0);
  }
  if (reads(Binding::kFieldB)) {
    slots.Bind(c, Binding::kFieldB, {state.field_b, bindings.Sampler(draw.field_b_wraps ? kLinearWrap : kLinearClamp)}, 0);
  }
  for (uint32_t i = 0; i < kBindingCount; ++i) {
    const TextureRef& ref = draw.textures[i];
    if (!reads(Binding(i)) || Binding(i) == Binding::kFieldA || Binding(i) == Binding::kFieldB || !ref.texture) {
      continue;
    }
    const TextureKind kind = Binding(i) == Binding::kEnvironmentCube ? TextureKind::kCube : TextureKind::k2D;
    const TextureBinding binding = context.textures->Bind(commands, ref);
    slots.Bind(c, Binding(i), bindings.Slot(binding, kind), binding.found ? frame::BorderMode(ref.sampling) : 0);
  }
  if (state.reversed) {
    c.flags[0] |= kFlagReversedDepth;
  }
  c.deferred[0] = row < 0 ? 0u : uint32_t(row);
  if (with_surfaces) {
    c.deferred[1] = work.surfaces->bases | work.surfaces->glowing << kGlowingShift;
    if (row >= 0 && work.surfaces->glowing != 0) {
      context.lights->SetGroundGlows();
    }
    slots.Fix(kSurfaceMapsSlot, {surfaces.maps, bindings.Sampler(kLinearClamp)});
    slots.Fix(kSurfaceLooksSlot, {surfaces.looks, bindings.Sampler(kPointClamp)});
    slots.Fix(kSurfacePicturesSlot, {surfaces.pictures, bindings.Sampler(draw.textures[uint32_t(Binding::kSandDiffuse)].sampling)});
  }
  if (bounce != nullptr) {
    std::copy_n(bounce->grid.result, 4, c.bounce_result);
  }
  commands->SetPipeline(pipeline);
  if (with_surfaces && k.surfaces_vs != nullptr) {
    std::array<rhi::TextureBinding, kVertexSurfaceSlots> vertex_slots;
    std::copy_n(slots.slots().begin(), kVertexFieldSlots, vertex_slots.begin());
    vertex_slots[kVertexGrassColourSlot] = slots.slots()[kBindingSlots[uint32_t(Binding::kGrassColour)]];
    vertex_slots[kVertexSurfaceMapsSlot] = slots.slots()[kSurfaceMapsSlot];
    commands->SetTextures(rhi::Stage::kVertex, 0, vertex_slots);
  } else {
    commands->SetTextures(rhi::Stage::kVertex, 0, std::span(slots.slots()).first(kVertexFieldSlots));
  }
  if (traced) {
    // The ray traced entry reads eight 2D slots (render_terrain.hlsl): the ray scene's texture array takes slot 8.
    std::array<rhi::TextureBinding, kSlots> traced_slots = slots.slots();
    traced_slots[kWaterRayAtlasSlot] = reflections.atlas;
    if (raytracing::ReflectView()) {
      c.flags[0] |= kFlagReflectView;
    }
    commands->SetTextures(rhi::Stage::kFragment, 0, traced_slots);
    raytracing::BindReflections(commands, reflections, 0);
  } else {
    commands->SetTextures(rhi::Stage::kFragment, 0, slots.slots());
  }
  if (lit) {
    // The point lights, then the bounce's result for the fill's pixels (the point lights again on a frame without it: the
    // entries read it only when its size is set).
    const rhi::Buffer* const storage[] = {context.point_lights, bounce != nullptr ? bounce->result : context.point_lights};
    commands->SetStorageBuffers(rhi::Stage::kFragment, 0, storage);
  }
  const rhi::BufferBinding vertex_buffer = {vertices, 0};
  commands->SetVertexBuffers(0, std::span(&vertex_buffer, 1));
  for (size_t i = 0; i < lists.size(); ++i) {
    if (lists[i].indices == nullptr || lists[i].ranges.empty()) {
      continue;
    }
    // The fins along Z take U from z (the console's VS c5.x = -1 for the second draw).
    if (draw.kind == DrawKind::kFins) {
      c.fin_direction[0] = i == 0 ? 1.0f : -1.0f;
    }
    commands->PushUniformsBoth(0, c);
    commands->SetIndexBuffer({lists[i].indices, 0}, index_format);
    for (const IndexRange& range : lists[i].ranges) {
      commands->DrawIndexed(range.count, range.first);
    }
  }
}

// The record's shared state on the frame, its field textures uploaded when their encoding changed. False when they
// could not be made.
bool BeginRecord(const TerrainWork& work, frame::FrameContext& context, FrameTerrainResources& r, RecordState& state) {
  if (!r.Fields(context, *work.fields, &state.field_a, &state.field_b)) {
    return false;
  }
  state.reversed = context.view->depth_range[0] > context.view->depth_range[1];
  context.Resume();
  context.commands->SetViewport(context.ViewViewport());
  context.commands->SetScissor(context.FullScissor());
  return true;
}

}  // namespace

bool WarmGroundGBufferPipeline(const frame::FrameContext& context, bool* pending) {
  *pending = false;
  FrameTerrainResources& r = context.cache->Get<FrameTerrainResources>();
  if (!r.Init(context) || !r.ground_gbuffer()) {
    return true;
  }
  bool ground_pending = false;
  bool perimeter_pending = false;
  const bool ground = r.Pipeline(context, DrawKind::kGround, Entry::kGBuffer, &ground_pending, true) != nullptr || ground_pending;
  const bool perimeter = !r.FillsGBuffer(DrawKind::kPerimeter) || r.Pipeline(context, DrawKind::kPerimeter, Entry::kGBuffer, &perimeter_pending, true) != nullptr || perimeter_pending;
  *pending = ground_pending || perimeter_pending;
  return ground && perimeter;
}

namespace {

// The draw group a draw is in, for the Deferred Pass option's views (render_frame.h kDrawGroup*).
uint32_t DrawGroupOf(DrawKind kind) {
  switch (kind) {
    case DrawKind::kFins:
    case DrawKind::kPatches:
    case DrawKind::kShellBase:
    case DrawKind::kShell:
    case DrawKind::kPerimeterShellBase:
    case DrawKind::kPerimeterShell: return kDrawGroupGrass;
    case DrawKind::kWater: return kDrawGroupWater;
    default: return 0;
  }
}

}  // namespace

uint32_t TerrainWork::DrawGroups() const {
  uint32_t groups = 0;
  for (const TerrainDraw& draw : draws) {
    groups |= DrawGroupOf(draw.kind);
  }
  return groups;
}

bool TerrainWork::ReadsSceneCopy() const {
  const auto reads = [](const TextureRef& texture) { return texture.texture == TargetTexture(Target::kSceneColourCopy); };
  return std::ranges::any_of(draws, [&](const TerrainDraw& draw) { return std::ranges::any_of(draw.textures, reads); });
}

bool TerrainWork::Record(frame::FrameContext& context) const {
  FrameTerrainResources& r = context.cache->Get<FrameTerrainResources>();
  if (!r.Init(context)) {
    return false;
  }
  if (draws.empty() || !fields || !context.has_targets() || !context.view || !context.buffers) {
    return true;
  }
  RecordState state;
  if (!BeginRecord(*this, context, r, state)) {
    return false;
  }
  // In the deferred renderer's forward step the ground colour its fill drew is left out.
  const bool remainder = context.deferred_remainder && context.lights != nullptr;
  for (const TerrainDraw& draw : draws) {
    if (remainder && FillRow(r, draw, *context.lights) >= 0) {
      continue;
    }
    if (context.draw_groups != 0 && (DrawGroupOf(draw.kind) & context.draw_groups) == 0) {
      continue;
    }
    RecordDraw(*this, context, r, state, draw, -1);
  }
  return true;
}

bool TerrainWork::RecordGBuffer(frame::FrameContext& context) const {
  FrameTerrainResources& r = context.cache->Get<FrameTerrainResources>();
  if (context.lights == nullptr || !r.Init(context) || !r.ground_gbuffer() || draws.empty() || !fields || !context.has_targets() || !context.view || !context.buffers) {
    return true;
  }
  RecordState state;
  bool began = false;
  bool left = false;
  for (const TerrainDraw& draw : draws) {
    const int32_t row = FillRow(r, draw, *context.lights);
    if (row < 0) {
      left = true;
      continue;
    }
    if (!began && !(began = BeginRecord(*this, context, r, state))) {
      return true;  // nothing filled: the forward step draws the whole record
    }
    RecordDraw(*this, context, r, state, draw, row);
  }
  return left;
}

bool TerrainWork::MayFillGBuffer() const {
  return !draws.empty() && fields != nullptr;
}

}  // namespace detip::native::render::terrain

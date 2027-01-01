#pragma once

// The garden ground's draws in a pass (docs/native_renderer.md 3.8): the native diggable surface module's draw
// (game/diggablesurface/diggablesurface_render.cpp, diggableSurfaceDraw and diggableSurfaceDrawScreenMask) builds one
// TerrainWork per block of the console's draws, as the old game's native terrain built its TerrainWork
// (src/native/terrain, ported here). A record holds the draws in the game's order, each with its constants and its
// textures as TextureRefs; the encoded fields and the long grass fins it shares with the other records of the frame;
// the garden setup's meshes as BufferIds made once. Nothing in it points into the game's memory.
//
// The ground is drawn as a 129 x 129 grid with the console's patch interpolation done in the vertex shaders, so the
// tessellation factor pass has nothing to feed. Drawn so far: the ground colour, the ice, the long grass fins and
// patches, the perimeter meshes, the grass shells, the water and the screen mask. Not yet: the projected decal and the
// reflection pass' stencil prime (docs/native_renderer.md 9, Round 5).

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::terrain {

// The ground's grids: 129 x 129 vertices, 128 cells a side, centred on the origin.
constexpr uint32_t kGridVertices = 129;
constexpr uint32_t kGridCells = kGridVertices - 1;

// The texture bindings, in the shader's order (shaders/render_terrain.hlsl). The field textures are the record's own
// (FieldImages) and bound by the renderer.
enum class Binding : uint32_t {
  kFieldA, kFieldB, kSoilDiffuse, kDepthRamp, kGrassColour, kSoilNormal, kScreenMask, kParallaxHeight, kOcclusion, kSandDiffuse, kSandNormal, kSnowDiffuse, kSnowNormal, kShadowMap0, kShadowMap1, kIceEarth, kIceNormal, kIceHeight, kIceAlpha, kFinAlpha,
  kPatchTexture, kPerimeterColour, kPerimeterNormal, kPerimeterOcclusion, kPerimeterHeight, kShellFur, kShellTip, kWaterBump0, kWaterBump1, kSceneColour, kSceneColourPoint, kEnvironmentCube, kReflection, kSceneDepth,
  kCount,
};
constexpr uint32_t kBindingCount = uint32_t(Binding::kCount);

// The slot each binding is bound to, as shaders/render_terrain.hlsl names it (BindingOf): bindings no draw reads together
// share one (terrain_work_frame.cpp checks every kind of draw).
constexpr std::array<uint32_t, kBindingCount> kBindingSlots = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 2, 3, 2, 3, 4, 5, 5, 6, 3, 9, 10, 11, 2, 3, 2, 3, 4, 5, 15, 6, 7};

// g_Flags.x bits; g_Flags.y holds the alpha to mask control byte.
constexpr uint32_t kFlagToneMap = 1;
constexpr uint32_t kFlagWhiteLine = 2;
constexpr uint32_t kFlagAlphaTest = 4;
constexpr uint32_t kFlagAlphaToMask = 8;
constexpr uint32_t kFlagScreenSpaceReflection = 16;  // the water traces the reflected models in screen space
constexpr uint32_t kFlagReversedDepth = 32;          // set by the renderer from the pass' view
constexpr uint32_t kFlagReflectView = 64;            // a test's view of the water's traced reflection alone (DETIP_REFLECT_VIEW=1)

// TerrainConstants (shaders/render_terrain.hlsl, b0 space 4), field for field. Matrices are the game's constant rows
// (register i is row i, the transpose of the D3DX matrix).
struct TerrainConstants {
  float view_projection[4][4];
  float screen_projection[3][4];
  float shadow_uv[2][4][4];
  float shadow_depth[2][4];
  float height_decode[4];
  float shadow_fade[4];
  float camera_position[4];
  float ambient[4];
  float sun_direction[4];
  float sun_colour[4];
  float screen_offset[4];
  float extra_direction[4];
  float extra_colour[4];
  float dried_tint[4];
  float white_line_filter[4];
  float white_line[4];
  float ice_edge[4];
  float ice_absorption[4];
  float ice_refraction[4];
  float ice_tiling[4];
  float ice_colour[4];
  float fin_direction[4];
  float wind[4];
  float fin_grid[4];
  float alpha_test[4];
  uint32_t flags[4];
  uint32_t borders[(kBindingCount + 3) / 4][4];  // each binding's border mode, filled by the renderer
  float patch_corners[4];
  float patch_tint[4];
  float perimeter_kill[4];
  float shell_layer[4];
  float shell_wind[4];
  float shell_perimeter_mix[4];
  float water_scroll[4];
  float water_specular[4];
  float water_aspect[4];
  float clip_plane[4];
  uint32_t deferred[4];  // x the deferred renderer's light row for the ground's fill (TerrainGroundGBufferPS), y the bases with mods' packets (GroundSurfaces::bases) and four bits up those that glow (GroundSurfaces::glowing)
  uint32_t bounce_result[4];  // the shells' Lit entries: xy the ray traced bounce's result's size (0: no bounce this frame)

  uint32_t& Border(Binding b) { return borders[uint32_t(b) / 4][uint32_t(b) % 4]; }
};
static_assert(sizeof(TerrainConstants) == 960, "TerrainConstants must match the shader's constant buffer");

// The two field textures as the game encodes them (diggableSurfaceUploadFields, docs/re/terrain_draw.md 3.3), texel
// (x, z) at row z: A is (height, dried, grass length, mud), B (sand, snow, 0, 0), eight bits each.
struct FieldImages {
  static constexpr uint32_t kTexels = kGridVertices * kGridVertices;
  std::array<uint8_t, kTexels * 4> a{};
  std::array<uint8_t, kTexels * 4> b{};
  uint64_t serial = 0;  // changes whenever the contents do
};

// One vertex of the long grass fin grid (diggableSurfaceBuildFinBuffers, docs/re/terrain_draw.md 3.4).
struct FinVertex {
  float position[3];
  float normal[3];
  uint8_t texcoord0[4];  // as the shader reads it: x brightness, y unused, z long grass, w dried
  float texcoord1[2];
};
static_assert(sizeof(FinVertex) == 36);

// The fin grid placed twice in a row (the fins' top edges, then their ground edges: the vertex shader tells them apart
// by the index), vertex z * 129 + x.
struct FinMesh {
  std::vector<FinVertex> vertices;  // 2 * 129 * 129
  uint64_t serial = 0;
};

// The vertex layouts of the garden setup's meshes (game/db/db_types.h): float elements as the shaders read them.
enum class MeshLayout : uint8_t {
  kLongGrass,  // position, normal, texcoord 0 (4), texcoord 1 (2): 48 bytes, its vertices four times in a row
  kPerimeter,  // position, normal, binormal, tangent, texcoord 0, 1, 2 (2), colour (4): 80 bytes
  kWater,      // position: 12 bytes
};

// A mesh made once (Renderer::buffers): its vertices, a triangle list of 32 bit indices.
struct TerrainMesh {
  BufferId vertices;
  BufferId indices;
  uint32_t index_count = 0;
};

// The console's draws a terrain draw stands for (docs/re/terrain_draw.md).
enum class DrawKind : uint8_t {
  kGround,              // D3: the ground colour on the grid
  kIce,                 // D4: the ice overlay on the grid, blended INVSRCALPHA / SRCALPHA
  kFins,                // D1a and D1b: the long grass fins along X, then along Z
  kScreenMask,          // M1: the ground in the screen mask, colour write R, B and A
  kPatches,             // D2: a long grass patch mesh
  kPerimeter,           // D5: a perimeter mesh's colour
  kPerimeterMask,       // M2: a perimeter mesh in the screen mask
  kShellBase,           // D7, layer 0 on the grid
  kShell,               // D7, layers 1 to 11 on the grid
  kPerimeterShellBase,  // D7, layer 0 on a perimeter mesh
  kPerimeterShell,      // D7, layers 1 to 11 on a perimeter mesh
  kWater,               // W1, W2: the water quad and meshes
  kCount,
};

// One draw: what it draws with, on which geometry.
struct TerrainDraw {
  DrawKind kind = DrawKind::kGround;
  TerrainMesh mesh;            // the mesh kinds; the others draw the grid or the fins
  bool field_b_wraps = false;  // the ice reads field B with wrapping addresses
  TerrainConstants constants{};
  std::array<TextureRef, kBindingCount> textures{};  // none for the field textures
};

struct GroundSurfaces;  // ground_surfaces.h

class TerrainWork final : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // terrain_work_frame.cpp
  // The deferred renderer's fill (render_frame.h): the ground colour into the G-buffer, lit by the lighting pass with
  // the ground's own maths; the rest (the ice, the grass, the perimeter meshes) draw forward after the lighting.
  bool RecordGBuffer(frame::FrameContext& context) const override;
  bool MayFillGBuffer() const override;
  // Its grass (the shells, the fins and the patches) and its water (the Deferred Pass option's Grass and Water).
  uint32_t DrawGroups() const override;
  bool ReadsSceneCopy() const override;  // the water
  // The ground for ray queries (terrain_work_rays.cpp): the field and height decode of the ground colour's draw.
  void GatherRays(raytracing::RayGather& gather) const override;

  std::vector<TerrainDraw> draws;  // in the game's order
  std::shared_ptr<const FieldImages> fields;
  std::shared_ptr<const FinMesh> fins;  // for the fins' draws
  std::shared_ptr<const GroundSurfaces> surfaces;  // the mods' packets the ground colour shows; null for none
  float width = 512.0f;                 // the garden's side in world units: the grid's
};

// The deferred renderer's ground fill pipeline, handed to a pipeline worker ahead of its first frame
// (Renderer::WarmDeferred) into the targets of `context`; *pending while it is being made, false when it could not be
// made (terrain_work_frame.cpp).
bool WarmGroundGBufferPipeline(const frame::FrameContext& context, bool* pending);

}  // namespace detip::native::render::terrain

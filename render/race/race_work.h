#pragma once

// The race's track (docs/native_competitions.md, docs/native_device_draw.md): what the race's draw
// (entitySceneControlPinataCompetitionRace2_meInstDraw, 0x823B1E70) drew by hand on the console's device. A RaceWork
// holds its draws in the game's order, each a kind (the shader pair the original set), its geometry, its blend and
// depth state, its textures by the original's fetch slot and the constant registers its shaders read. The ground grid
// is the game's own buffers, made once (meSetupDirectXStuff) and named by BufferId; the water quad's corners are
// constants over the renderer's unit quad. Nothing in a record points into the game's memory.
//
// The ground and its grass shells are drawn as the original drew them: the whole grid once for every eight cells of
// the track the camera keeps, moved along by the world rows (VS c12 to c15). The background's perimeter meshes, their
// long grass and their grass shells are its garden setup's meshes in the renderer's buffers, drawn at the lap the hud
// shows (and the neighbour one) by VS c12.x. The shaders (shaders/render_race.hlsl) are ported line for line from the
// game's assembled ones (data/race_shaders).
//
// In the deferred renderer (docs/native_deferred.md 11.21) the ground and the perimeter meshes fill the G-buffer, lit by
// the race's own light (deferred::LightKind::kRace); the grass shells, the long grass and the water draw forward after
// the lighting.

#include <array>
#include <cstdint>
#include <vector>

#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::race {

// The shader pairs the race's draw sets.
enum class RaceKind : uint8_t {
  kGround,  // VS 0x82BF2624 / PS 0x82BF3F00: the track's ground on the grid
  kShell,   // VS 0x82BF23E4 / PS 0x82BF4030: a grass shell layer over the grid
  kWater,   // VS 0x82BF2414 / PS 0x82BF3F10: the water below the track (the draw's second pass)
  kPerimeter,           // VS 0x82BF23D4 / PS 0x82BF3F80: a perimeter mesh of the background's garden setup
  kFins,                // VS 0x82BF2404 / PS 0x82BF3FC0: a long grass patch mesh, its four copies of fins
  kPerimeterShellBase,  // VS 0x82BF23F4 / PS 0x82BF4020: grass shell layer 0 on a perimeter mesh
  kPerimeterShell,      // VS 0x82BF23F4 / PS 0x82BF4000: grass shell layers 1 to 11 on a perimeter mesh
  kCount,
};

// The fetch slots the race's shaders read: tf0 to tf15 in the pixel shaders, tf16 the vertex shaders' texture (the
// bank texture's heights).
constexpr uint32_t kFetchSlots = 17;
constexpr uint32_t kVertexFetchSlot = 16;
constexpr uint32_t kShadowFetchSlot = 14;

// RaceConstants.flags[0] bits.
constexpr uint32_t kFlagReversedDepth = 1;  // set by the renderer from the pass' view
constexpr uint32_t kFlagAlphaTest = 2;      // the fixed function alpha test: passes above alpha_reference
constexpr uint32_t kFlagToneMap = 4;        // PS bool b132: the game's 1.5 x / (x + 1) tone curve (the shells)

// RaceConstants (shaders/render_race.hlsl), field for field: the registers as the original set them (register i is
// row i, the transpose of the D3DX matrix).
struct RaceConstants {
  float vs[16][4];               // VS c0 to c15
  float quad[4];                 // the water: its quad's far corner (x, y, z); native, the original's DrawVerticesUP
  float ps[4][4];                // PS c0 to c3
  float ps_high[9][4];           // PS c247 to c255
  uint32_t flags[4];             // x: kFlag* bits; y: the shadow map's border mode (frame::BorderMode); z: native, the deferred renderer's light row for a fill
  float alpha_reference[4];      // x: ALPHAREF
  float vs_c20[4];               // VS c20: the sun's direction (the perimeter's and the fins' light)
  float vs_c247[4];              // VS c247: the long grass copies (0, 1 / n, n, 1e-5)
};
static_assert(sizeof(RaceConstants) == 544, "RaceConstants must match the shader's constant buffer");

// The ground grid's vertex as the game writes it (g_declPos3Uv, 20 bytes).
struct GridVertex {
  float position[3];
  float uv[2];
};
static_assert(sizeof(GridVertex) == 20);

// The vertices a kind draws: the ground grid, the water's unit quad, a perimeter mesh's (db::dbGardenPerimeterVertex_s,
// 80 bytes) or a long grass mesh's four copies (db::dbGardenLongGrassVertex_s, 48 bytes).
enum class RaceInput : uint8_t { kGrid, kQuad, kPerimeterMesh, kLongGrassMesh };

// The grid made once (Renderer::buffers): its vertices and a triangle list of 32 bit indices; or a garden setup
// mesh's, made when the race first draws it.
struct RaceMesh {
  BufferId vertices;
  BufferId indices;
  uint32_t index_count = 0;
};

// How a draw blends and tests depth (the device's words the original set around each).
enum class RaceBlend : uint8_t { kNone, kAlpha };
enum class RaceDepth : uint8_t { kOff, kTest, kTestWrite };

struct RaceDraw {
  RaceKind kind = RaceKind::kGround;
  RaceMesh mesh;  // the grid draws; the water draws the renderer's unit quad
  RaceBlend blend = RaceBlend::kNone;
  RaceDepth depth = RaceDepth::kOff;
  RaceConstants constants{};
  std::array<TextureRef, kFetchSlots> textures{};  // by the original's fetch slot, none where unset
  // Native: the scene's ambient colour, which the ground's own light has none of, for the deferred renderer's light row
  // (the improved lighting's occlusion tints by it).
  float ambient[3] = {};
};

class RaceWork final : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // race_work_frame.cpp
  // The ground's and the perimeter meshes' draws into the deferred renderer's G-buffer; the rest is left to the forward
  // step after the lighting.
  bool RecordGBuffer(frame::FrameContext& context) const override;
  bool MayFillGBuffer() const override;
  // Its grass (the shells and the fins) and its water (the Deferred Pass option's Grass and Water).
  uint32_t DrawGroups() const override;

  std::vector<RaceDraw> draws;  // in the game's order
};

// The ground's and the perimeter meshes' G-buffer fill pipelines handed to the pipeline workers ahead of the deferred
// path (Renderer::WarmDeferred), on the fill's targets. False when they could not be made; *pending while a worker makes
// them.
bool WarmGBufferPipelines(const frame::FrameContext& context, bool* pending);

}  // namespace detip::native::render::race

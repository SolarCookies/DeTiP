#pragma once

// The deferred renderer's lighting (docs/native_deferred.md 2): the frame's light table, which the G-buffer fills add
// each lit record's lighting to, and the lighting pass, which lights every pixel the fills wrote with the game's own
// maths (shaders/render_deferred.hlsl, the light functions shared with the forward shaders through
// shaders/render_lighting.hlsli).
//
// A row is one lighting, of one of four kinds: a model lit by the sun (draw modes 1 and 2, and none: the sun, its sky
// light from the other side, the ambient, the camera the specular is seen from and the sun's shadow), the ground (its
// own sun, second light and ambient; its shadow the screen mask's, which its fill keeps), a model lit by a room's point
// lights (draw modes 5 and 6; the lights themselves in the frame's rooms, with their projected textures), or the race's
// track (its ground's own light or its perimeter meshes'; its shadow the race's own taps, which its fill keeps). Records
// lit the same share a row; a pixel keeps its row's index in the G-buffer. A frame has at most kMaxLightRows rows and
// kMaxRooms rooms; a record whose lighting finds no room draws forward after the lighting, as one without a G-buffer
// form does.

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "render/render_types.h"

namespace detip::native::render::rhi {
struct Buffer;
struct Texture;
}

namespace detip::native::render::frame {
struct FrameContext;
}

namespace detip::native::render::deferred {

// The rows one frame holds: the lighting pass's constants stay within the 4 KB every backend binds. The rooms: each
// room's two projected textures take two of the lighting pass's texture slots.
constexpr uint32_t kMaxLightRows = 12;
constexpr uint32_t kMaxRooms = 2;

// The sun's shadow a row receives (shaders/render_deferred.hlsl kShadow*).
enum class SunShadow : uint32_t { kNone, kSingle, kDual };

// Whose maths light a row's pixels (shaders/render_deferred.hlsl kKind*). Two bits: the Deferred Pass option's Light
// Rows view packs a frame's kinds in a word.
enum class LightKind : uint32_t { kSun, kGround, kRoom, kRace };

// Which of the race's lights a kRace row is, in its shadow[3] (shaders/render_deferred.hlsl kRace*, RaceLight): the
// track's ground (RaceGroundPS) or the background's perimeter meshes (RacePerimeterPS). A race row holds the race's sun
// (its direction, colour and the scene's ambient), the camera, the race's shadow map's projection and depth row as a
// single map's (inner_shadow, inner_depth: for Soft Shadows and the ray traced shadows' reach) and the shadow's ambient
// share (PS c254.x) in extra_direction[3].
enum class RaceLight : uint32_t { kTrack, kPerimeter };

// One row, as shaders/render_deferred.hlsl's LightRow reads it.
struct LightRow {
  float sun_direction[4] = {};    // the way the sunlight travels
  float sun_colour[4] = {};
  float extra_colour[4] = {};     // the sky's light: from the sun's other side, or the ground's second light
  float extra_direction[4] = {};  // the ground's second light: the way it travels
  float ambient[4] = {};
  float camera_position[4] = {};
  float inner_shadow[4][4] = {};  // the world to the inner map's (or the single map's) texture space; a room's first light's projective space
  float outer_shadow[4][4] = {};  // a room: its second light's
  float inner_depth[4] = {};      // the depth a map stores for a point: dot(world, xyz) + w; a room's first spot's depth row
  float outer_depth[4] = {};
  uint32_t shadow[4] = {};        // x SunShadow, y 1 when the outer map's border fades, z LightKind, w the room's index (a race row: RaceLight)
};
static_assert(sizeof(LightRow) == 272, "LightRow as render_deferred.hlsl lays it out");

// A room's lights, as shaders/render_deferred.hlsl's RoomRow reads them (models/model_work.h ModelRoomLights): its
// row holds the lights' projections and the spots' depth rows, this the rest.
struct RoomRow {
  float colour[2][4] = {};       // colour times intensity, w the intensity
  float position[2][4] = {};     // w the reach
  float depth_w[2][4] = {};      // a spot's shadow depth is its depth row over this one
  float orientation[3][4] = {};  // mode 5: the second light's orientation rows, its gobo's lookup
  float unit_position[4] = {};   // mode 5: where that lookup measures from
  uint32_t flags[4] = {};        // x the room's bits of the models' flags (models/model_work.h kModelFlagSpot to kModelFlagProjector1, kModelFlagCubeShadow and kModelFlagGoboCube)
};
static_assert(sizeof(RoomRow) == 176, "RoomRow as render_deferred.hlsl lays it out");

// RoomRow::flags' bit for a second light whose gobo is a cube texture (models/model_work.h kModelFlagGoboCube): it is
// bound at the room's cube slot, not its second projector slot.
constexpr uint32_t kRoomGoboCube = 8192;

// A point light of the improved lighting (docs/native_deferred.md 11.8): where it is, how far it reaches and its colour,
// times its intensity and the option's strength.
struct PointLight {
  float position[3] = {};
  float reach = 0.0f;
  float colour[3] = {};
  // A glowing model's light (Emissive Lights): its true colour is its pixels' emissive (texture times the vertex
  // factors, which the CPU does not know), which the night's glow reads from the G-buffer (post/dof_work_frame.cpp).
  bool emissive = false;
  // Lights only the night's glow, not the scene in the lighting pass (a model that shines: its colour is only known from
  // its pixels).
  bool night_only = false;
  // Lights the night's glow too. Off for a light whose pool the game itself already lifts out of the night's darkness
  // (the cursor's glow), so it is not lit twice.
  bool glows = true;
  // Tints what it lights in its own colour, the surface giving mostly its brightness (a glowing pinata's: the Sherbat's
  // blue glow reads blue on the green lawn, not the lawn's green lit a little; docs/native_deferred.md 11.16).
  bool tints = false;
  // A glowing thing's light (a glowing model's or pinata's, Emissive Lights) whose glowing texels the ray traced bounce
  // lights from when it runs (docs/native_sdl_raytracing.md 13 and 18): the night's glow then leaves its pool out.
  bool bounce_source = false;
  // Which light it is from frame to frame (a glowing model's, or one part of it), for the lights of glowing things that
  // go off the view (LightMemory, deferred_light_memory.h); 0 for a light the scene keeps whether it is seen or not.
  uint32_t source = 0;
  // A pinata's: it moves, so it is remembered off the view only briefly.
  bool moves = false;
  // A light a mod's author placed. It's no stand in for a glowing surface, so it stays on with the ray traced lights. It may
  // be brighter than 1, and the night's glow then keeps its hue, where it holds each channel of the others under 1.
  bool authored = false;
  // The cone it shines in (light_cone.h), 0 for all round.
  uint32_t cone = 0;
};

// The scene's point lights as the game captured them for a frame, shared by the records that saw it (Garden Lights).
using SceneLights = std::vector<PointLight>;

// The most point lights a frame lights with (shaders/render_lighting.hlsli kPointLightsMax); past it the rest are left out.
constexpr uint32_t kMaxPointLights = 256;

// The frame's rows and rooms, filled on the render thread as the G-buffer is, and its point lights.
class LightTable {
 public:
  void Clear() {
    count_ = 0;
    room_count_ = 0;
    points_.clear();
    scenes_.clear();
    ground_glows_ = false;
  }
  // The row lit as `row`, added when the frame has none like it yet; -1 when the frame's rows are all taken.
  int32_t Find(LightRow row);
  // The row of a model lit by a room: its lighting `row` (LightKind::kRoom), the room's lights and the two textures
  // they project. -1 when the frame's rows or rooms are all taken.
  int32_t FindRoom(LightRow row, RoomRow room, const std::array<TextureRef, 2>& projectors);

  // The scene's lights a record saw (Garden Lights), each scene's once; only its authored ones with `authored_only`.
  void AddScene(const std::shared_ptr<const SceneLights>& scene, bool authored_only);
  // One more light (a glowing model's, Emissive Lights).
  void AddPoint(const PointLight& light);
  const std::vector<PointLight>& points() const { return points_; }

  // The G-buffer holds ground that glows (a mod's packet), which the lighting pass then adds (RecordLighting).
  void SetGroundGlows() { ground_glows_ = true; }
  bool ground_glows() const { return ground_glows_; }

  uint32_t count() const { return count_; }
  const LightRow& row(uint32_t index) const { return rows_[index]; }
  uint32_t room_count() const { return room_count_; }
  const RoomRow& room(uint32_t index) const { return rooms_[index].lights; }
  const std::array<TextureRef, 2>& projectors(uint32_t index) const { return rooms_[index].projectors; }

 private:
  struct Room {
    RoomRow lights;
    std::array<TextureRef, 2> projectors{};
  };

  std::array<LightRow, kMaxLightRows> rows_{};
  uint32_t count_ = 0;
  std::array<Room, kMaxRooms> rooms_{};
  uint32_t room_count_ = 0;
  std::vector<PointLight> points_;
  std::vector<const SceneLights*> scenes_;
  bool ground_glows_ = false;
};

// The frame's point lights binned into screen tiles as seen through `view` (shaders/render_lighting.hlsli PointLightsAt):
// uploaded into a storage buffer the lighting pass and the forward step's grass shells read. Every frame of the deferred
// path has one, empty (no lights) when the table has none; null only when the device cannot make it.
const rhi::Buffer* BuildPointLights(frame::FrameContext& context, const View& view, const LightTable& lights);

// The point lights BuildPointLights binned this frame, for the passes after the opaque step (the depth of field's
// darkness lifts the night around them, post/dof_work_frame.cpp); empty on a frame drawn forward or with none.
std::span<const PointLight> FramePointLights(const frame::FrameContext& context);
// Whether this frame's opaque step was drawn deferred (BuildPointLights ran for it), so its G-buffer is this frame's.
bool FrameDrawnDeferred(const frame::FrameContext& context);

// The fills' depth (kMainDepth as the G-buffer fill left it) copied before the forward step draws over it, so the
// night's glow tells a surface drawn forward (fur shells, the race's grass, water containers) from the G-buffer's own and lights
// it in its own colour (post/dof_work_frame.cpp, docs/native_deferred.md 11.13). Kept only on a frame with improved
// lights; FrameFillDepth is null on any other frame.
void KeepFillDepth(frame::FrameContext& context);
const rhi::Texture* FrameFillDepth(const frame::FrameContext& context);

// The sky's light of this frame's first lit row (its ambient, the sky's light from the sun's other side and a quarter of
// the sun), for Sky and Fog (post/dof_work_frame.cpp); false on a frame drawn forward or with no lit row.
bool FrameSkyLight(const frame::FrameContext& context, float (&colour)[3]);

// The ray traced lighting the lighting pass reads (raytracing/ray_lighting.h, docs/native_sdl_raytracing.md 12): its
// history at half resolution (shaders/render_ray_read.hlsli), the camera its distances are measured from, and which of
// its results stand in for the pass's own: the lights' shadows (the sun's maps, the rooms' spot and cube maps, and
// shadows for the point lights, which have none of their own), and the occlusion at its strength (in Soft Occlusion's
// place). Null history: none this frame.
struct RayLightInputs {
  // A test's view of the results in place of the lit scene (DETIP_RAY_VIEW=1): the screen mask keeps the game's shadow
  // for it to show beside them.
  static bool View();
  const rhi::Buffer* history = nullptr;
  uint32_t width = 0, height = 0;
  float camera[3] = {};
  bool shadows = false;
  float occlusion = 0.0f;
  // The ray traced bounce's result (raytracing/ray_bounce.h, docs/native_sdl_raytracing.md 13) at half resolution, the
  // same size as the history, and the camera its distances are measured from. Null: none this frame.
  const rhi::Buffer* bounce = nullptr;
  uint32_t bounce_width = 0, bounce_height = 0;
  float bounce_camera[3] = {};
  bool bounce_view = false;  // a test's view of it in place of the lit scene (raytracing::BounceView)
  // The ray traced lights' result (raytracing/ray_direct.h, docs/native_sdl_raytracing.md 17) at the same half resolution,
  // and its camera: the lights' light in the point lights' place. Null: none this frame.
  const rhi::Buffer* direct = nullptr;
  uint32_t direct_width = 0, direct_height = 0;
  float direct_camera[3] = {};
};

// What the lighting pass writes (shaders/render_deferred.hlsl kOutput*): the lit scene, or for the Deferred Pass option's
// views (deferred/deferred_debug_view.h) one of its parts alone: the light as if every surface were white, the sun's
// shadow and the occlusion's openness (red and green), the point lights' light, or the ray traced bounce's.
enum class LightingOutput : uint32_t { kLit, kLight, kTerms, kPools, kBounce };

// The lighting pass: every pixel the fills wrote lit into the pass's colour target, the scene's clear colour left where
// they wrote none. `view` is the camera the fills drew with; its depth is read from kMainDepth, so the pass draws into
// no depth target. False when its shaders or pipeline could not be made.
bool RecordLighting(frame::FrameContext& context, const View& view, const LightTable& lights, const rhi::Buffer* point_lights, const RayLightInputs& rays = {}, LightingOutput output = LightingOutput::kLit);

// The lighting pass's pipeline, handed to a pipeline worker ahead of the first deferred frame (Renderer::WarmDeferred)
// into the colour target of `context`; *pending while it is being made, false when it could not be made.
bool WarmLighting(const frame::FrameContext& context, bool* pending);

}  // namespace detip::native::render::deferred

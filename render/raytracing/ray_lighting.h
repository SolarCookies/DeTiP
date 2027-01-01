#pragma once

// The ray traced lighting (docs/native_sdl_raytracing.md 12, stage R6): soft shadows for the game's lights and ambient
// occlusion, traced through the frame's ray scene (ray_scene.h) at half the frame's resolution and gathered over the
// frames before (a temporal denoise), for the deferred renderer's lighting pass to read in place of its shadow maps and
// of Soft Occlusion (deferred/deferred_lighting.h RayLightInputs).
//
// Each frame, between the G-buffer fill and the lighting:
//
// 1. RayLightCS (shaders/render_ray_light.hlsl): a sample a half resolution pixel, from the point the full resolution
//    pixel at twice its place shows: the shadow of its main light (the sun as a small disc, or a room's first light as
//    a small sphere), of a room's second light, of one of the improved lighting's point lights in its tile (picked by
//    how much each lights the point, so over the frames the shadows are weighted by their light), and a short occlusion
//    ray over its normal's hemisphere.
// 2. RayAccumulateCS (render_ray_accumulate.hlsl): the samples gathered with the history where the camera of the frame
//    before saw each point, held within the spread of this frame's samples round it so moving shadows leave no trail.
// 3. The screen mask's sun shadow drawn from the result (render_ray_mask.hlsl), so the grass shells drawn forward after
//    the lighting take the ray traced shadow too.
//
// The models the forward step draws after the lighting (a fur's shells, transparent models) read the history at their
// own pixels (FrameRayLight, docs/native_sdl_raytracing.md 15), so they are shaded as the surfaces they lie on.
//
// Render thread only. Nothing here reaches the game, so replays cannot see it.

#include <array>
#include <cstdint>
#include <map>

#include "render/deferred/deferred_lighting.h"
#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render {

namespace frame {
struct FrameContext;
}

namespace raytracing {

class RayScene;

// What a frame's ray traced lighting does: the shadows' softness (0 off; 1 the house style's light size) and the
// occlusion's strength (0 off; 1 the house style's).
struct RayLightingOptions {
  float shadows = 0.0f;
  float occlusion = 0.0f;
  float shadow_fade[4] = {};  // the game's fade of the ground's sun shadow (RayGather::shadow_fade), 0 radius by day
  bool any() const { return shadows > 0.0f || occlusion > 0.0f; }
};

// The ray traced lighting this frame gave, for the models the forward step draws after the lighting: the history (16
// bytes a half resolution pixel, render_ray_accumulate.hlsl), its size, the camera its distances are measured from, and
// what it holds. Null history: none this frame.
struct FrameRayLight {
  const rhi::Buffer* history = nullptr;
  uint32_t width = 0, height = 0;
  float camera[3] = {};
  bool shadows = false;
  float occlusion = 0.0f;  // the occlusion's strength, 0 off
};
const FrameRayLight& FrameRayLightOf(const frame::FrameContext& context);

class RayLighting {
 public:
  // Outside every pass, once the fill has drawn and the point lights are binned: the frame's samples traced and
  // gathered. `view` is the camera the fill drew with. Fills `inputs` for the lighting pass and returns true; false
  // (inputs left empty) when the scene has no top level structure this frame or the shaders cannot be had.
  bool Record(frame::FrameContext& context, const View& view, const deferred::LightTable& lights, const rhi::Buffer* point_lights, const RayScene& scene, const RayLightingOptions& options, deferred::RayLightInputs* inputs);

  // In a render pass on the screen mask (its colour loaded), after Record made shadows: their sun shadow drawn into
  // its red. `view` as Record's.
  void RecordScreenMask(frame::FrameContext& context, const View& view);

  // Every buffer let go and the history forgotten (ray tracing turned off, or the device stops).
  void Clear();

 private:
  bool EnsureBuffers(rhi::Device* device, uint32_t width, uint32_t height);

  rhi::Device* device_ = nullptr;
  uint32_t width_ = 0, height_ = 0;  // the half resolution's size
  rhi::BufferPtr samples_;
  std::array<rhi::BufferPtr, 2> history_;  // the frame before's and this frame's, by turns
  uint32_t current_ = 0;
  bool have_history_ = false;
  uint64_t last_frame_ = 0;
  uint32_t last_flags_ = 0;
  float prev_view_projection_[4][4] = {};
  float prev_camera_[3] = {};
  float camera_[3] = {};
  bool shadows_ = false;  // this frame's Record traced shadows (RecordScreenMask draws them)
  uint32_t seed_ = 0;
  std::map<uint32_t, const rhi::GraphicsPipeline*> mask_pipelines_;  // by the screen mask's format
  bool logged_ = false;
};

}  // namespace raytracing
}  // namespace detip::native::render

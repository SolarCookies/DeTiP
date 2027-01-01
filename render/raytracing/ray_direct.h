#pragma once

// Ray traced lights (docs/native_sdl_raytracing.md 17 and 18): the light of the frame's emitters (ray_emitters.h, the
// glowing texels of the ray scene's glowing draws: the props' glowing strips and slits, the glowing pinatas' patterns,
// the signs' bulbs) at each pixel, traced through the frame's ray scene (ray_scene.h), with their shadows and the shape
// of what glows: a glowing strip lights the ground right beside it, its light falling off with the square of the
// distance, and the prop it is set in casts its shadow. No light of the game's data (a point, a reach, a pool) stands in
// for a glowing surface: with the option on the improved lighting's point lights are all off (models/model_work_frame.cpp
// AddLights).
//
// Each frame, between the G-buffer fill and the lighting, at half the frame's resolution, resampled (ReSTIR, reservoir
// based spatiotemporal importance resampling):
//
// 1. RayDirectCS (shaders/render_ray_direct.hlsl): candidates picked from the emitters by power, one kept in each
//    pixel's reservoir by how much it would light the pixel's surface, its shadow ray, then the frame before's reservoir
//    where the camera of the frame before saw the point taken in.
// 2. RayDirectSpatialCS (shaders/render_ray_direct_spatial.hlsl): the reservoirs of a few pixels round each taken in
//    where they were made for a surface like its own, the kept point's shadow ray, and the pixel's light.
// 3. RayDirectAccumulateCS: the light gathered with the frames before where the camera of the frame before saw each
//    point, held within the spread of this frame's light round it (render_ray_accumulate.hlsl's way, in colour).
// 4. RayDirectFilterCS (shaders/render_ray_direct_filter.hlsl), twice: the gathered light smoothed over the pixels round
//    each of the same surface and of a like light (an edge stopping a trous filter, its taps 1 and then 2 pixels apart),
//    so the noise left goes and the shadows' edges stay.
//
// The lighting pass (shaders/render_deferred.hlsl RayDirectRead) lights every surface the fill drew by the result in
// the point lights' place, and the night's glow (post/dof_work_frame.cpp, shaders/render_post_raylights.hlsl) lights it
// again after the game's darkness, as the pools did.
//
// Render thread only. Nothing here reaches the game, so replays cannot see it.

#include <array>
#include <cstdint>

#include "render/deferred/deferred_lighting.h"
#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render {

namespace frame {
struct FrameContext;
}

namespace raytracing {

class RayScene;
struct FrameEmitters;

// What a frame's ray traced lights do: their strength (0 off; 1 the house style's).
struct RayDirectOptions {
  float strength = 0.0f;
};

// The frame's ray traced lights, for the night's glow (post/dof_work_frame.cpp): the gathered result (24 bytes a half
// resolution pixel: the light that lights the surface's colour and the light that tints it as six halves, the second
// none, the point's distance from `camera`, the frames gathered, one word spare) and its size. Null result: none this
// frame.
struct FrameRayDirect {
  const rhi::Buffer* result = nullptr;
  uint32_t width = 0, height = 0;
  float camera[4] = {};
};
const FrameRayDirect& FrameRayDirectOf(const frame::FrameContext& context);

// A test's view of the result in place of the night's glow (DETIP_RAY_LIGHTS_VIEW=1): the lights' light on a white
// surface.
bool RayDirectView();

class RayDirect {
 public:
  // Outside every pass, once the fill has drawn: the emitters' light resampled, traced and gathered at the frame's
  // pixels. `view` is the camera the fill drew with. False when the scene has no top level structure or no emitter this
  // frame, or the shaders cannot be had.
  bool Record(frame::FrameContext& context, const View& view, const RayScene& scene, const FrameEmitters& emitters, const RayDirectOptions& options, deferred::RayLightInputs* inputs);

  // Every buffer let go and the history forgotten (the option turned off, or the device stops).
  void Clear();

 private:
  bool EnsureBuffers(rhi::Device* device, uint32_t width, uint32_t height);

  rhi::Device* device_ = nullptr;
  uint32_t width_ = 0, height_ = 0;  // the half resolution's size
  rhi::BufferPtr temporal_;   // each pixel's reservoir after the candidates and the frame before's
  rhi::BufferPtr kept_;       // after its neighbours': the next frame's frame before
  rhi::BufferPtr samples_;    // each pixel's light this frame
  std::array<rhi::BufferPtr, 2> history_;  // the frame before's and this frame's gathered light, by turns
  std::array<rhi::BufferPtr, 2> filtered_;  // the gathered light after the filter's first pass and its second
  uint32_t current_ = 0;
  bool have_history_ = false;
  uint64_t last_frame_ = 0;
  float prev_view_projection_[4][4] = {};
  float prev_camera_[3] = {};
  uint32_t seed_ = 0;
  bool logged_ = false;
};

}  // namespace raytracing
}  // namespace detip::native::render

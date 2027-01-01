#pragma once

// The ray traced bounce (docs/native_sdl_raytracing.md 13, stage R7, and 18): light that bounces once off what the sun,
// the rooms' lights and the glowing texels light, and the light the glowing texels give their surroundings (the
// Sherbat's blue, the lava, the props' glowing strips), gathered into a grid of probes round where the camera looks and
// traced through the frame's ray scene (ray_scene.h), so it falls only where a glowing thing can see.
//
// Each frame, between the G-buffer fill and the lighting:
//
// 1. RayBounceTraceCS (shaders/render_ray_bounce.hlsl): half the probes (a checkerboard that swaps each frame) each send
//    kRaysPerProbe rays over the sphere. A ray that hits the front of a surface brings back that surface's colour (its
//    material row's albedo times its vertex colours', ray_scene.h) lit by the sun where the sun reaches it, by the
//    rooms' lights through their projected textures and gobos, and by an emitter point (ray_emitters.h) where it sees
//    it; the glow is the emitters' light at the probe itself, each ray's thread a point picked by power and its shadow
//    ray. Each probe keeps the two as an ambient cube (six directions), gathered over the frames. While the ray traced
//    lights light the emitters' light at each pixel (ray_direct.h), the glow is left out, so nothing is lit twice.
// 2. RayBounceApplyCS: at half the frame's resolution, the probes round each pixel's point, weighted by where it lies
//    between them and by which side of the surface they are on, read in its normal's direction: the bounce for the
//    lighting pass (render_deferred.hlsl), the glow for the night's glow (post/dof_work_frame.cpp), which shows it after
//    the game's darkness as the glow pools do.
// 3. What the forward step draws after the lighting (the grass shells' Lit entries, the fur shells and transparent
//    models through ModelRayPS) reads the probes at its own points (FrameBounce), and the night's glow reads them for
//    the surfaces drawn forward well in front of the fill's (docs/native_sdl_raytracing.md 14).
//
// The grid follows the camera in whole cells: a probe is kept in the slot its cell takes modulo the grid's size, and a
// slot whose cell changed starts again. Render thread only. Nothing here reaches the game, so replays cannot see it.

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

// What a frame's bounce does: its strength (0 off; 1 the house style's), the bounced light's and the glow's alike, and
// the ray traced lights' strength this frame (0 off). While they light the emitters' light at each pixel the probes'
// glow is left out, and the emitters' light the bounce rays bring back is theirs, so the bounce agrees with the direct
// light it follows.
struct RayBounceOptions {
  float strength = 0.0f;
  float lights = 0.0f;
};

// The probe grid as the shaders that read the probes take it (shaders/render_ray_bounce_common.hlsli BounceGrid): its first
// cell, its size, and x the spacing, y how far off a surface a point is read in cells, z the bounce's strength, w the
// glow's; the camera the fill's result measured its distances from, and the result's size. Five rows of the shaders'
// constants.
struct BounceGrid {
  int32_t cell[4] = {};
  uint32_t size[4] = {};
  float params[4] = {};
  float camera[4] = {};
  uint32_t result[4] = {};
};

// The bounce this frame gave, for what is drawn after the lighting:
// * the night's glow (post/dof_work_frame.cpp): the half resolution result (RayBounceApplyCS's, 16 bytes a pixel: the
//   bounce and the glow as six halves, and the point's distance) and its size;
// * the forward step's grass shells, fur shells and transparent models (terrain and models), which read the probes at
//   their own points (docs/native_sdl_raytracing.md 14): the probes and the grid.
// Null result: no bounce this frame.
struct FrameBounce {
  const rhi::Buffer* result = nullptr;
  uint32_t width = 0, height = 0;
  const rhi::Buffer* probes = nullptr;
  BounceGrid grid;
};
const FrameBounce& FrameBounceOf(const frame::FrameContext& context);

// A test's view of the bounce in place of the lit scene (DETIP_BOUNCE_VIEW=1): red where the grid covers the point, green
// the glow, blue the bounce (times 4).
bool BounceView();

class RayBounce {
 public:
  // Outside every pass, once the fill has drawn and the emitters are built: the probes traced and the result for the
  // frame's pixels gathered. `view` is the camera the fill drew with. Fills `inputs`' bounce for the lighting pass and
  // returns true; false (inputs untouched) when the scene has no top level structure or emitters' buffers this frame or
  // the shaders cannot be had.
  bool Record(frame::FrameContext& context, const View& view, const deferred::LightTable& lights, const RayScene& scene, const FrameEmitters& emitters, const RayBounceOptions& options, deferred::RayLightInputs* inputs);

  // Every buffer let go and the probes forgotten (the option turned off, or the device stops).
  void Clear();

 private:
  bool EnsureBuffers(rhi::Device* device, uint32_t width, uint32_t height);

  rhi::Device* device_ = nullptr;
  uint32_t width_ = 0, height_ = 0;  // the half resolution's size
  std::array<rhi::BufferPtr, 2> probes_;  // the frame before's and this frame's, by turns
  uint32_t current_ = 0;
  bool have_probes_ = false;
  uint64_t last_frame_ = 0;
  rhi::BufferPtr result_;
  uint32_t seed_ = 0;
  bool logged_ = false;
};

}  // namespace raytracing
}  // namespace detip::native::render

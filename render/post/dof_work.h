#pragma once

// The depth of field, fog, darkness tint and light pools pass's work (ported from the old game's native renderer,
// dof_work.h): built by the native post module, recorded in the kDofFog pass (dof_work_frame.cpp) into the post
// surface (kPost), with the half size far field in kDownsample. Its sources are the scene's targets, the fog's turbulence
// (an installed texture) and the haze's noise, which the record brings.

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::post {

// DofConstants (shaders/render_post_dof.hlsl), row for row.
struct DofConstants {
  uint32_t samplers[4][4];  // the game's s0..s7 as (border mode, unused) pairs
  float screen_size[4];
  float screen_rect[4];
  float light_depth[4];
  float light_ray_bias[4];
  float light_ray[4];
  float light_view_to_world[3][4];
  float light_falloff[4];
  float light_centre[4];
  float dof_depth[4];
  float dof_far_range[4];
  float haze_strength[4];
  float haze_noise[4];
  float fog_colour[4];
  float fog_range[4];
  float dof_blend[4];
  float darkness_tint[4];
  float darkness[4];
  float fog_ray_bias[4];
  float fog_ray[4];
  float fog_view_to_world[3][4];
  float fog_camera[4];
  float cube_fog[4];
  float blur_blend[4];
  uint32_t light_cone[4];
};
static_assert(sizeof(DofConstants) == 32 * 16, "DofConstants must match the shader's constant buffer");

struct PoolLight {
  float falloff[4];
  float centre[4];
  float rect[4];  // min x, min y, max x, max y in game pixels: covers the projected sphere
  uint32_t cone = 0;  // the cone it shines in (deferred/light_cone.h), 0 for all round
};

enum class DofPass : uint8_t { kLightVolume, kDownsample, kDownsampleHaze, kComposite, kCompositeHeld, kCount };

// The game's texture slots of each pass (docs/re/post.md 4.1 to 4.3).
enum class DofSource : uint8_t { kSceneColour, kSceneColourCopy, kSceneDepth, kTurbulence, kCount };

// The haze's noise: kNoiseSize texels a side of two signed bytes.
constexpr uint32_t kNoiseSize = 32;

// The improved lighting's night glow target as this frame's depth of field pass drew it (the Deferred Pass option's
// Night Glow, deferred/deferred_debug_view.h); null when it drew none this frame.
const rhi::Texture* FrameNightGlow(const frame::FrameContext& context);

class DofWork : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // dof_work_frame.cpp
  bool DrawsWhole() const override { return true; }

  DofConstants constants{};
  // The sources besides the scene's targets: the fog's turbulence, an installed texture, and the haze's noise (read only
  // with haze set; uploaded once for as long as the records bring the same texels).
  TextureRef turbulence;
  std::shared_ptr<const std::vector<uint8_t>> noise;
  bool haze = false;
  std::vector<PoolLight> lights;
  // The screen the game's constants were made for (the light rects are in its pixels).
  uint32_t game_width = 1280;
  uint32_t game_height = 720;

 private:
  // The passes up to the composite over the post surface; false when that was not drawn.
  bool Compose(frame::FrameContext& context) const;
};

}  // namespace detip::native::render::post

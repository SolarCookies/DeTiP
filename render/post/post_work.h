#pragma once

// The exposure, bloom and colour curve pass's work (ported from the old game's native renderer, post_work.h): built by
// the native post module, recorded in the kExposureBloom pass (post_work_frame.cpp) over the post surface (kPost). The
// pass's constants, its parameters, the game's level sizes.

#include <algorithm>
#include <cstdint>

#include "render/render_frame.h"

namespace detip::native::render::post {

constexpr uint32_t kLevels = 6;  // the game's downsample levels: W / 2, W / 4, ... W / 64
constexpr uint32_t kBlurPasses[kLevels] = {3, 3, 3, 3, 3, 0};  // g_bloomBlurPassCount

// PostConstants (shaders/native_post.hlsl).
struct PostConstants {
  float box[9][4];
  float params[4];
  uint32_t flags[4];
  float curve[11][4];
  float exposure[4];
  float lum[4];
  float source_texel[4];
};

struct PostParams {
  bool auto_exposure = false;
  bool bloom = false;
  bool curve = false;
  float key = 0.0f, exposure_base = 1.0f, exposure_scale = 0.7f, adaptation_rate = 0.1f, luminance_power = 1.0f;
  uint32_t level = 3;
  float blur_radius = 1.0f;
  float bloom_strength = 1.1f;
  float curve_table[11] = {};  // C0..C9 and 1
};

// The size of downsample level i of a W x H image (postGetDownsampleSize).
inline void LevelSize(uint32_t width, uint32_t height, uint32_t level, uint32_t* w, uint32_t* h) {
  *w = std::max(width >> (level + 1), 1u);
  *h = std::max(height >> (level + 1), 1u);
}

enum class Pass : uint8_t { kBox9, kReduce, kGlow, kBright, kComposite, kLuminance, kAdapt, kStageComposite, kScreenBlur, kCount };

// postSetBox9Constants(dx, dy): the eight tap offsets and the 1/9 weights.
inline void SetBox9(PostConstants& c, float dx, float dy) {
  const float taps[8][2] = {{dx, 0}, {-dx, 0}, {0, dy}, {0, -dy}, {dx, dy}, {-dx, dy}, {dx, -dy}, {-dx, -dy}};
  for (int k = 0; k < 8; ++k) {
    c.box[k][0] = taps[k][0];
    c.box[k][1] = taps[k][1];
    c.box[k][2] = 0.0f;
    c.box[k][3] = k == 0 ? 1.0f : 0.0f;
  }
  c.box[8][0] = c.box[8][1] = c.box[8][2] = 1.0f / 9.0f;
  c.box[8][3] = 0.0f;
}

class PostWork : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // post_work_frame.cpp
  bool DrawsWhole() const override { return true; }

  PostParams params;
  // The screen the game's parameters were made for (its levels and texel offsets are in its pixels).
  uint32_t game_width = 1280;
  uint32_t game_height = 720;

 private:
  // The passes up to the composite over the post surface; false when that was not drawn.
  bool Compose(frame::FrameContext& context) const;
};

// The bloom of the rectangle DeTiP's viewport stage draws into (BloomStage): its downsamples to kStageLevel, the bright
// pass and the blurs, added back over the rectangle.
constexpr uint32_t kStageLevel = 3;

class StageBloomWork : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // post_work_frame.cpp

  uint32_t width = 0;  // the rectangle from the target's top left, in the target's pixels
  uint32_t height = 0;
  float strength = 1.1f;
};

// The screen blur effect (effectScreenBlur::draw, 0x82218DF0, and its drawBlur, 0x822189A8; docs/re/post.md 6.2): the
// pass's target as it is, downsampled twice with the 3x3 box (to half, then a quarter of its size, each tap half a
// destination texel from the centre, sampled linearly), then drawn back over the whole target mixed with the target as
// it was: blur * blurShare + scene * sceneShare. Recorded in the scene effects' stage 3 pass (the post surface).
class ScreenBlurWork : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // post_work_frame.cpp

  float blur_share = 0.0f;   // PS c0.x: the blur's strength times its amount
  float scene_share = 1.0f;  // PS c0.y: one less the amount
};

}  // namespace detip::native::render::post

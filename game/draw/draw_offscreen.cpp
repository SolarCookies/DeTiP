// draw_offscreen, native: the display's gamma ramp (from the per channel gamma, contrast and brightness the game keeps)
// and the sizes of the downsampled offscreen targets.

#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>

#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "math/math_pow.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native {

namespace {

namespace fpu = ml::fpu;

constexpr double kOneOver256 = std::bit_cast<double>(UINT64_C(0x3F70000000000000));  // 0x821612E0
constexpr float kRampScale = 65535.0f;                                                // 0x82161284
constexpr double kRampMin = 0.0;                                                      // 0x82161220
constexpr double kRampMax = 65535.0;                                                  // 0x821612D8

// MeTVBrightness (0x82BF2D44): the brightness of each TV type, the first the default contrast.
constexpr float kTvBrightness[draw::kTvTypes] = {std::bit_cast<float>(0x3F89999Au), std::bit_cast<float>(0x3F866666u), std::bit_cast<float>(0x3F851EB8u), std::bit_cast<float>(0x3F8851ECu), 1.0f};

// divw: 0 for a division by zero or INT_MIN / -1, as the generated code gives (the original traps on both first).
int32_t DivideWord(int32_t dividend, int32_t divisor) {
  if (divisor == 0 || (dividend == INT_MIN && divisor == -1)) {
    return 0;
  }
  return dividend / divisor;
}

}  // namespace

namespace draw {

drawGammaWorkspace_s* drawGetGammaWorkspace() {
  static drawGammaWorkspace_s gamma = {};
  return &gamma;
}

const drawGamma_s* drawGetGamma() {
  return &drawGetGammaWorkspace()->settings;
}

// The options screen's names for the settings (ui_xui_ingame_options_video_pending.h): the changed flag is the TV
// type, +20 the brightness and +24 the contrast (this file's contrast and brightness).
uint32_t* drawGammaTvType() {
  return &drawGetGammaWorkspace()->settings.changed;
}

float* drawGammaBrightness() {
  return &drawGetGammaWorkspace()->settings.contrast;
}

float* drawGammaContrast() {
  return &drawGetGammaWorkspace()->settings.brightness;
}

const float* drawGammaTvBrightness() {
  return kTvBrightness;
}

// meAdjust(index, gamma, contrast, brightness): ramp entry index (0 to 255) with the gamma's curve, the contrast and the
// brightness, in 0 to 65535.
int32_t meAdjust(int32_t index, float gamma, float contrast, float brightness) {
  const double level = static_cast<double>(static_cast<int64_t>(index)) * kOneOver256;
  const float exponent = 1.0f / gamma;
  const double curve = math::mathPow(static_cast<float>(level), exponent);
  const float offset = (contrast - 1.0f) * kRampScale;
  const float scale = brightness * kRampScale;
  double value = curve * scale + offset;
  if (value < kRampMin) {
    value = kRampMin;
  } else if (value > kRampMax) {
    value = kRampMax;
  }
  return fpu::ConvertToInt32TowardZero(value);
}
DETIP_NATIVE(sub_82204358, meAdjust);

// meUpdate(): every entry of the gamma ramp recalculated (red, green, blue per entry), then the ramp given to the
// device.
void meUpdate() {
  drawGammaWorkspace_s* gamma = drawGetGammaWorkspace();
  const drawGamma_s& settings = gamma->settings;
  for (uint32_t index = 0; index < kGammaRampEntries; ++index) {
    const int32_t entry = static_cast<int32_t>(index);
    gamma->red[index] = static_cast<uint16_t>(meAdjust(entry, settings.overall * settings.red, settings.contrast, settings.brightness));
    gamma->green[index] = static_cast<uint16_t>(meAdjust(entry, settings.green * settings.overall, settings.contrast, settings.brightness));
    gamma->blue[index] = static_cast<uint16_t>(meAdjust(entry, settings.blue * settings.overall, settings.contrast, settings.brightness));
  }
  render::renderDeviceSetGammaRamp(render::renderGetDevice(), 0, gamma->red);
}
DETIP_NATIVE(sub_82204410, meUpdate);

// drawGammaReset(): every gamma back to 1 and the ramp rebuilt, then again with the default contrast when the TV type
// was set or the contrast had changed, and again with a brightness of 1 when it had changed.
void drawGammaReset() {
  drawGamma_s& settings = drawGetGammaWorkspace()->settings;
  settings.red = 1.0f;
  settings.green = 1.0f;
  settings.blue = 1.0f;
  settings.overall = 1.0f;
  meUpdate();
  const float contrast = kTvBrightness[0];
  if (settings.changed != 0 || !(settings.contrast == contrast)) {
    settings.contrast = contrast;
    settings.changed = 0;
    meUpdate();
  }
  if (!(settings.brightness == 1.0f)) {
    settings.brightness = 1.0f;
    meUpdate();
  }
}
DETIP_NATIVE(sub_822044C8, drawGammaReset);

}  // namespace draw

namespace post {

// postGetDownsampleSize(level, width, height): the back buffer's size divided by 2 to the power of level + 1 (a height
// of at least 1). The original traps on the divisions the compiler checks (by zero, INT_MIN by -1); here they give 0.
void postGetDownsampleSize(uint32_t level, uint32_t* width, uint32_t* height) {
  const float exponent = static_cast<float>(static_cast<int32_t>(level) + 1);
  const double power = std::pow(2.0, static_cast<double>(exponent));
  const int32_t divisor = fpu::ConvertToInt32TowardZero(static_cast<double>(static_cast<float>(power)));
  const video::videoMainWorkspace_s* video = video::videoMainGetWorkspace();
  const int32_t backWidth = static_cast<int32_t>(video->params.width);
  const int32_t backHeight = static_cast<int32_t>(video->params.height);
  const int32_t downWidth = DivideWord(backWidth, divisor);
  int32_t downHeight = DivideWord(backHeight, divisor);
  *width = static_cast<uint32_t>(downWidth);
  if (downHeight == 0) {
    downHeight = 1;
  }
  *height = static_cast<uint32_t>(downHeight);
}
DETIP_NATIVE(sub_822049E8, postGetDownsampleSize);

// postGetLuminanceReadbackTextures(): the two luminance readback textures (g_luminanceReadbackTex, 0x82C3ADEC), which
// appMainBoot makes. On the console postLuminanceDownsample resolved the scene's luminance into one of them each frame
// and postLuminanceReadback averaged the other on the CPU for the auto exposure. Natively the renderer's post work keeps
// that chain on the GPU (render/post/post_work.h: the luminance levels and the adapted luminance), so nothing writes or
// reads them; they are kept as the game made them.
Ptr<gpu::D3DTexture>* postGetLuminanceReadbackTextures() {
  static Ptr<gpu::D3DTexture> textures[2] = {};
  return textures;
}

}  // namespace post

}  // namespace detip::native

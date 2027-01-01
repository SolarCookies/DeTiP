// draw_postprocess_depthoffield, native: the post process settings the CPU keeps: the darkness tint (an amount, a
// colour and a scale the scene scripts and scene controls set and the light volume pass reads back), the heat haze the
// weather sets, and the post parameters a scene script sets. The passes themselves (box filter constants, pixel shader
// creation, the depth resolve, the screen triangle, the luminance downsample and readback and the bloom) are the
// renderer's.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/draw/draw.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native {

namespace {

namespace fpu = ml::fpu;

constexpr float kByteScale = 255.0f;                                    // 0x82161110
constexpr float kInverseByteScale = std::bit_cast<float>(0x3B808081u);  // 0x82161114: 1 / 255
constexpr float kThird = std::bit_cast<float>(0x3EAAAAABu);             // 0x821612D0: 1 / 3

// A colour channel's byte from a float, as fctidz and the low byte of its result.
uint8_t ChannelByte(double value) {
  return static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(value));
}

// The post parameters copied into either order (the source's words and floats by name).
template <typename To>
void CopyPostParams(const draw::postParams_s* params, To* to) {
  to->mode = params->mode;
  to->b = params->b;
  to->e = params->e;
  for (int i = 0; i < 5; ++i) {
    to->a[i] = params->a[i];
  }
  to->c = params->c;
  to->d[0] = params->d[0];
  to->d[1] = params->d[1];
  for (int i = 0; i < 10; ++i) {
    to->f[i] = params->f[i];
  }
}

}  // namespace

namespace post {

// The post process settings (g_dofParam0, 0x82BF2CF8) at the guest's start values: the tint's scale and the two
// factors after the heat haze at 1.
postSettings_s* postGetSettings() {
  static postSettings_s settings = [] {
    postSettings_s start = {};
    start.unknown_18 = 1.0f;
    start.unknown_24 = 1.0f;
    start.unknown_28 = 1.0f;
    return start;
  }();
  return &settings;
}

// The heat haze constants (g_dofParam0 + 32): five floats from the settings' +0x20.
weather::weatherPostHeatHaze_s* postGetHeatHazeParams() {
  return reinterpret_cast<weather::weatherPostHeatHaze_s*>(&postGetSettings()->unknown_20);
}

// postSetDarknessTint(red, green, blue, amount, scale, force) (name proposed): the darkness tint set from a colour of 0
// to 1 per channel. While a forced tint holds, an unforced setter only moves it darker: the amount and scale up to the
// new ones, each colour channel down to the new one.
void postSetDarknessTint(float r, float g, float b, float desaturation, float gain, uint32_t instant) {
  draw::drawDesaturation_s* tint = draw::drawGetDesaturation();
  if (tint->enabled == 0 || instant != 0) {
    tint->enabled = instant;
    tint->desaturate = desaturation;
    tint->gain = gain;
    const float blueByte = b * kByteScale;
    const float greenByte = g * kByteScale;
    const float redByte = r * kByteScale;
    tint->rgb[2] = ChannelByte(blueByte);
    tint->rgb[0] = ChannelByte(redByte);
    tint->rgb[1] = ChannelByte(greenByte);
    return;
  }
  const uint8_t oldBlue = tint->rgb[2];
  const float oldAmount = tint->desaturate;
  const uint8_t oldGreen = tint->rgb[1];
  const uint8_t oldRed = tint->rgb[0];
  const float oldScale = tint->gain;
  tint->enabled = instant;
  tint->desaturate = std::max(desaturation, oldAmount);
  const float oldGreenFloat = static_cast<float>(oldGreen);
  const float oldRedFloat = static_cast<float>(oldRed);
  tint->gain = std::max(gain, oldScale);
  const float blueByte = b * kByteScale;
  const float oldBlueFloat = static_cast<float>(oldBlue);
  const double newBlue = std::min(oldBlueFloat, blueByte);
  const float greenByte = g * kByteScale;
  const double newGreen = std::min(oldGreenFloat, greenByte);
  const float redByte = r * kByteScale;
  const double newRed = std::min(oldRedFloat, redByte);
  tint->rgb[2] = ChannelByte(newBlue);
  tint->rgb[1] = ChannelByte(newGreen);
  tint->rgb[0] = ChannelByte(newRed);
}
DETIP_NATIVE(sub_822065B0, postSetDarknessTint);

// postGetDarknessTint(colour, amount) (name proposed): the tint's colour as floats of 0 to 1 scaled by its scale, with
// a third in its fourth channel, and the amount with three zeros after it.
void postGetDarknessTint(ml::mlVec4* colour, ml::mlVec4* amount) {
  const draw::drawDesaturation_s* tint = draw::drawGetDesaturation();
  colour->x = static_cast<float>(tint->rgb[0]) * kInverseByteScale;
  colour->y = static_cast<float>(tint->rgb[1]) * kInverseByteScale;
  colour->z = static_cast<float>(tint->rgb[2]) * kInverseByteScale;
  colour->w = kThird;
  *amount = {tint->desaturate, 0.0f, 0.0f, 0.0f};
  const float green = colour->y;
  const float blue = colour->z;
  colour->x *= tint->gain;
  colour->y = green * tint->gain;
  colour->z = tint->gain * blue;
}
DETIP_NATIVE(sub_822066E0, postGetDarknessTint);

}  // namespace post

namespace draw {

// The darkness tint, the settings' +0x10 (0x82BF2D08).
drawDesaturation_s* drawGetDesaturation() {
  return reinterpret_cast<drawDesaturation_s*>(&post::postGetSettings()->unknown_10);
}

postParams_s* drawGetPostParams() {
  static postParams_s params = {};
  return &params;
}

// sceneSetPostParams(params, copy): the post parameters taken from a scene script, written to the caller's copy (its
// words first) and to the renderer's own.
void sceneSetPostParams(const postParams_s* params, postParamsCopy_s* copy) {
  CopyPostParams(params, copy);
  CopyPostParams(params, drawGetPostParams());
}
DETIP_NATIVE(sub_82206CE8, sceneSetPostParams);

}  // namespace draw

}  // namespace detip::native

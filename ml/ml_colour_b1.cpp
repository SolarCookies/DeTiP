// ml_colour_b1, native: colours, blended as packed RGBA dwords.

#include "ml/ml_colour_b1.h"

#include <algorithm>

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

constexpr float kByteMax = 255.0f;  // 0x82161110

}  // namespace

// mlColourBlendPacked(a, b, t): the packed colours a and b (r in the top byte, then g, b, a) mixed per channel as
// a * t + b * (1 - t). Each channel is kept to 0..255 by fsel (a NaN becomes 0) and truncated, and the low byte
// of the 64 bit result is packed back.
uint32_t mlColourBlendPacked(uint32_t a, uint32_t b, float t) {
  const float inverse_t = 1.0f - t;
  uint32_t packed = 0;
  for (int shift = 24; shift >= 0; shift -= 8) {
    const float from = static_cast<float>((a >> shift) & 0xFF);
    const float to = static_cast<float>((b >> shift) & 0xFF);
    const float mixed = to * inverse_t + from * t;
    const float clamped = std::min(std::max(0.0f, mixed), kByteMax);
    packed |= static_cast<uint32_t>(static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(clamped))) << shift;
  }
  return packed;
}
DETIP_NATIVE(sub_82242120, mlColourBlendPacked);

}  // namespace detip::native::ml

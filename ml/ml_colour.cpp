// ml_colour, native: colours, between a float4 (r, g, b, a in 0..1) and a packed RGBA dword.

#include "ml/ml_colour.h"

#include <algorithm>
#include <bit>

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

constexpr float kByteMax = 255.0f;                                    // 0x82161110
constexpr float kInverseByteMax = std::bit_cast<float>(0x3B808081u);  // 0x82161114: 1 / 255 as a float

// One channel to a byte. Above 1 it becomes 1 (fsel on value - 1, so a NaN is kept), then it is scaled to 255 and
// truncated, and the low byte of the 64 bit result is kept: a negative channel wraps instead of becoming 0.
uint8_t PackChannel(float value) {
  const float clamped = std::min(value, 1.0f);
  return static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(clamped * kByteMax));
}

}  // namespace

// mlColourPackFromV4(out, colour): the float4 colour (r, g, b, a) as four bytes in the same order. Returns out.
uint8_t* mlColourPackFromV4(uint8_t* out, const float* colour) {
  for (int channel = 0; channel < 4; ++channel) {
    out[channel] = PackChannel(colour[channel]);
  }
  return out;
}
DETIP_NATIVE(sub_82242398, mlColourPackFromV4);

// mlColourUnpackToV4(colour, out): the packed colour (r in the top byte, then g, b, a) as a float4, each channel the
// byte over 255.
void mlColourUnpackToV4(uint32_t colour, mlVec4* out) {
  out->x = static_cast<float>(colour >> 24) * kInverseByteMax;
  out->y = static_cast<float>((colour >> 16) & 0xFF) * kInverseByteMax;
  out->z = static_cast<float>((colour >> 8) & 0xFF) * kInverseByteMax;
  out->w = static_cast<float>(colour & 0xFF) * kInverseByteMax;
}
DETIP_NATIVE(sub_82242310, mlColourUnpackToV4);

}  // namespace detip::native::ml

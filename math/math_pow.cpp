// math_pow, native: a fast power, from a polynomial log2 and exp2 of the float's bits.

#include "math/math_pow.h"

#include <bit>
#include <cstdint>

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::math {

namespace fpu = ml::fpu;

namespace {

constexpr float kZero = 0.0f;  // 0x8215C724
constexpr float kOne = 1.0f;   // 0x8215C734

// log2(1 + t) for t in 0..1, highest power first, signs alternating as the original folds them into fmsubs.
constexpr float kLog2[9] = {
    std::bit_cast<float>(0x3C11672Du),  // 0x8216127C
    std::bit_cast<float>(0x3D4DEFCAu),  // 0x82161278
    std::bit_cast<float>(0x3E09C359u),  // 0x82161274
    std::bit_cast<float>(0x3E74F925u),  // 0x82161270
    std::bit_cast<float>(0x3EB12664u),  // 0x8216126C
    std::bit_cast<float>(0x3EF4E6D3u),  // 0x82161268
    std::bit_cast<float>(0x3F389AF8u),  // 0x82161264
    std::bit_cast<float>(0x3FB8A9F6u),  // 0x82161260: about 1 / ln 2
    std::bit_cast<float>(0x3351DE13u),  // 0x8216125C: about 0
};

// exp2(f) for f in -1..1, highest power first.
constexpr float kExp2[6] = {
    std::bit_cast<float>(0x3AF86540u),  // 0x82161258
    std::bit_cast<float>(0x3C129325u),  // 0x82161254
    std::bit_cast<float>(0x3D64D0E6u),  // 0x82161250
    std::bit_cast<float>(0x3E75E776u),  // 0x8216124C
    std::bit_cast<float>(0x3F317295u),  // 0x82161248: about ln 2
    std::bit_cast<float>(0x3F7FFFFEu),  // 0x82161244: about 1
};

constexpr uint32_t kMantissa = 0x007FFFFF;
constexpr uint32_t kOneExponent = 0x3F800000;
constexpr uint32_t kSign = 0x80000000;

}  // namespace

// mathPow(x, y) (name proposed): x to the power y, as 2 to the y log2(x). The log takes x's exponent and a polynomial
// of its mantissa; the result's whole part goes straight into the exponent bits and its fraction through a polynomial.
// A zero x gives 1 for a zero y and 0 for any other. A negative x is taken as |x|, the result negated when the integer
// part of y is odd (fractional powers of negatives are not NaN). Nothing guards the exponent from wrapping.
float mathPow(float x, float y) {
  if (x == kZero) {
    return y == kZero ? kOne : kZero;
  }
  const uint32_t bits = std::bit_cast<uint32_t>(x);
  const float t = std::bit_cast<float>((bits & kMantissa) | kOneExponent) - kOne;
  float log2 = fpu::NegMulSub(t, kLog2[0], kLog2[1]);
  log2 = fpu::MulSub(log2, t, kLog2[2]);
  log2 = fpu::MulAdd(log2, t, kLog2[3]);
  log2 = fpu::MulSub(log2, t, kLog2[4]);
  log2 = fpu::MulAdd(log2, t, kLog2[5]);
  log2 = fpu::MulSub(log2, t, kLog2[6]);
  log2 = fpu::MulAdd(log2, t, kLog2[7]);
  log2 = fpu::MulAdd(log2, t, kLog2[8]);
  const int16_t exponent = static_cast<int16_t>(static_cast<int>((bits >> 23) & 0xFF) - 127);
  const float power = (log2 + static_cast<float>(exponent)) * y;

  // The whole part is the low half of the truncated integer, sign extended.
  const int16_t whole = static_cast<int16_t>(fpu::ConvertToInt32TowardZero(power));
  const float fraction = power - static_cast<float>(whole);
  float scale = kOne;
  if (fraction != kZero) {
    scale = fpu::MulAdd(fraction, kExp2[0], kExp2[1]);
    scale = fpu::MulAdd(scale, fraction, kExp2[2]);
    scale = fpu::MulAdd(scale, fraction, kExp2[3]);
    scale = fpu::MulAdd(scale, fraction, kExp2[4]);
    scale = fpu::MulAdd(scale, fraction, kExp2[5]);
  }
  if ((bits & kSign) != 0 && (fpu::ConvertToInt32TowardZero(y) & 1) != 0) {
    scale = -scale;
  }
  const uint32_t exponent_bits = static_cast<uint32_t>(static_cast<int32_t>(whole)) << 23;
  return std::bit_cast<float>(std::bit_cast<uint32_t>(scale) + exponent_bits);
}
DETIP_NATIVE(sub_82249110, mathPow);

}  // namespace detip::native::math

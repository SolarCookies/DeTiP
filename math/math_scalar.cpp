// math_scalar, native: single values of the math library, and sine and cosine together.

#include "math/math_scalar.h"

#include <bit>
#include <cmath>
#include <cstdint>

#include "math/math_scalar_b4.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::math {

namespace fpu = ml::fpu;

namespace {

constexpr float kOne = 1.0f;                                    // 0x82000AB0
constexpr float kNearZero = std::bit_cast<float>(0x3727C5ACu);  // 0x821613DC: 1e-5

// mathSinCos works in double. The constants sit together from 0x820482F0.
constexpr double kInversePi = std::bit_cast<double>(UINT64_C(0x3FD45F306DC9C883));     // 0x820482F0: 1 / pi
constexpr double kLargestAngle = std::bit_cast<double>(UINT64_C(0x41AA39DE00000000));  // 0x820482F8: 220000000, past which the result is a NaN
constexpr double kOutOfRange = std::bit_cast<double>(UINT64_C(0xFFF8000000000000));    // 0x82048300: the NaN given past it
constexpr double kPositive = 1.0;                                                      // 0x8204830C, a float
constexpr double kNegative = -1.0;                                                     // 0x82048310, a float
constexpr double kHalf = 0.5;                                                          // 0x82048314, a float
constexpr double kPiHigh = std::bit_cast<double>(UINT64_C(0x400921FB54400000));        // 0x82048318: pi, its high bits
constexpr double kPiLow = std::bit_cast<double>(UINT64_C(0x3DE0B4611A600000));         // 0x82048320: pi less kPiHigh

// The odd series for sine, sin(r) = r * (1 + r^2 * P(r^2)): the coefficients of P from the constant term upwards, close
// to the Taylor ones noted (0x82048328 to 0x82048360).
constexpr double kSinSeries[] = {
    std::bit_cast<double>(UINT64_C(0xBFC5555555555555)),  // -1 / 3!
    std::bit_cast<double>(UINT64_C(0x3F811111111110B0)),  // 1 / 5!
    std::bit_cast<double>(UINT64_C(0xBF2A01A01A013E1A)),  // -1 / 7!
    std::bit_cast<double>(UINT64_C(0x3EC71DE3A524F063)),  // 1 / 9!
    std::bit_cast<double>(UINT64_C(0xBE5AE6454B5DC0AB)),  // -1 / 11!
    std::bit_cast<double>(UINT64_C(0x3DE6123C686AD430)),  // 1 / 13!
    std::bit_cast<double>(UINT64_C(0xBD6AE420DC08499C)),  // -1 / 15!
    std::bit_cast<double>(UINT64_C(0x3CE880FF6993DF95)),  // 1 / 17!
};

// A magnitude less a number of half turns, in two parts of pi: the high part has bits to spare, so its product is exact.
double LessHalfTurns(double magnitude, double half_turns) {
  return (magnitude - kPiHigh * half_turns) - kPiLow * half_turns;
}

// fsel in double: `on_not_negative` when `test` is zero or more, else `otherwise` (a NaN test picks `otherwise`).
double SelectDouble(double test, double on_not_negative, double otherwise) {
  return test >= 0.0 ? on_not_negative : otherwise;
}

// The sine series at r, already reduced to -pi/2..pi/2: P by Horner from the top coefficient.
double SinSeries(double r) {
  const double r_sq = r * r;
  double p = kSinSeries[7];
  for (int i = 6; i >= 0; --i) {
    p = p * r_sq + kSinSeries[i];
  }
  return (kPositive + p * r_sq) * r;
}

}  // namespace

// mathInvSqrt(value): 1 / mathSqrt(value).
float mathInvSqrt(float value) {
  return kOne / mathSqrt(value);
}
DETIP_NATIVE(sub_8292B7B0, mathInvSqrt);

// mathRecip(value): 1 / value.
float mathRecip(float value) {
  return kOne / value;
}
DETIP_NATIVE(sub_8292B810, mathRecip);

// mathIsNearZero(value): whether mathAbs(value) is under 1e-5. A NaN is not. The magnitude comes back as a double and
// is compared as the float it was.
bool mathIsNearZero(float value) {
  const float magnitude = static_cast<float>(mathAbs(value));
  return magnitude < kNearZero;
}
DETIP_NATIVE(sub_8292B820, mathIsNearZero);

// mathSinCos(angle, sin_out, cos_out): the sine and cosine of the angle in radians, worked out in double: the angle is
// reduced by the nearest multiple of pi (for the sine) and that less a half (for the cosine), in two parts of pi, and
// both go through the same series. Past 220000000 either way both are a NaN; a zero angle gives its own sign of zero
// as the sine. sin_out is written first.
void mathSinCos(double angle, float* sin_out, float* cos_out) {
  const double magnitude = std::fabs(angle);
  const double sign = SelectDouble(angle, kPositive, kNegative);
  const double half_turns = static_cast<double>(fpu::ConvertToInt64(kInversePi * magnitude));
  double sine = SinSeries(LessHalfTurns(magnitude, half_turns));
  double cosine = SinSeries(LessHalfTurns(magnitude, half_turns - kHalf));
  if ((fpu::ConvertToInt64TowardZero(half_turns) & 1) != 0) {
    sine = -sine;
    cosine = -cosine;
  }
  sine *= sign;
  const double past_largest = magnitude - kLargestAngle;
  cosine = SelectDouble(past_largest, kOutOfRange, cosine);
  sine = SelectDouble(past_largest, kOutOfRange, sine);
  if (std::bit_cast<uint64_t>(magnitude) == 0) {
    sine = angle;
  }
  *sin_out = static_cast<float>(sine);
  *cos_out = static_cast<float>(cosine);
}
DETIP_NATIVE(sub_8292B858, mathSinCos);

}  // namespace detip::native::math

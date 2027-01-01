// math_trig, native: trigonometry. Sine and cosine work in double from the angle; the inverse functions work in float
// on short polynomial series.

#include "math/math_trig.h"

#include <bit>
#include <cmath>
#include <cstdint>

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::math {

namespace fpu = ml::fpu;

namespace {

constexpr float kZero = 0.0f;                                      // 0x82000AC0
constexpr float kOne = 1.0f;                                       // 0x82000AB0
constexpr float kMinusOne = -1.0f;                                 // 0x82000AC4
constexpr float kHalf = 0.5f;                                      // 0x82000AB8
constexpr float kTwo = 2.0f;                                       // 0x82000AB4
constexpr float kQuarter = 0.25f;                                  // 0x8212F904
constexpr float kHalfPi = std::bit_cast<float>(0x3FC90FDBu);       // 0x82161234
constexpr float kMinusHalfPi = std::bit_cast<float>(0xBFC90FDBu);  // 0x82161230
constexpr float kPi = std::bit_cast<float>(0x40490FDBu);           // 0x8216123C

// Sine and cosine, in double. The constants sit together from 0x820482F0.
constexpr double kInversePi = std::bit_cast<double>(UINT64_C(0x3FD45F306DC9C883));     // 0x820482F0: 1 / pi
constexpr double kLargestAngle = std::bit_cast<double>(UINT64_C(0x41AA39DE00000000));  // 0x820482F8: 220000000, past which the result is a NaN
constexpr double kOutOfRange = std::bit_cast<double>(UINT64_C(0xFFF8000000000000));    // 0x82048300: the NaN given past it
constexpr double kPositive = 1.0;                                                      // 0x8204830C, a float
constexpr double kNegative = -1.0;                                                     // 0x82048310, a float
constexpr double kHalfTurn = 0.5;                                                      // 0x82048314, a float
constexpr double kPiHigh = std::bit_cast<double>(UINT64_C(0x400921FB54400000));        // 0x82048318: pi, its high bits
constexpr double kPiLow = std::bit_cast<double>(UINT64_C(0x3DE0B4611A600000));         // 0x82048320: pi less kPiHigh

// The odd series for sine, sin(r) = r * (1 + z * P(z)) with z = r^2: the coefficients of P from the highest power down
// (0x82048360 to 0x82048328), close to the Taylor ones noted.
constexpr double kSinSeries[] = {
    std::bit_cast<double>(UINT64_C(0x3CE880FF6993DF95)),  // 1 / 17!
    std::bit_cast<double>(UINT64_C(0xBD6AE420DC08499C)),  // -1 / 15!
    std::bit_cast<double>(UINT64_C(0x3DE6123C686AD430)),  // 1 / 13!
    std::bit_cast<double>(UINT64_C(0xBE5AE6454B5DC0AB)),  // -1 / 11!
    std::bit_cast<double>(UINT64_C(0x3EC71DE3A524F063)),  // 1 / 9!
    std::bit_cast<double>(UINT64_C(0xBF2A01A01A013E1A)),  // -1 / 7!
    std::bit_cast<double>(UINT64_C(0x3F811111111110B0)),  // 1 / 5!
    std::bit_cast<double>(UINT64_C(0xBFC5555555555555)),  // -1 / 3!
};

// The arctangent series, atan(t) = t * (k1 - k3 z + k5 z^2 - ... + k13 z^6) with z = t^2 (0x820481A4 to 0x820481BC).
constexpr float kATan1 = std::bit_cast<float>(0x3F7FFFB7u);   // 0x820481A4
constexpr float kATan3 = std::bit_cast<float>(0x3EAA93F3u);   // 0x820481A8
constexpr float kATan5 = std::bit_cast<float>(0x3E4AB85Du);   // 0x820481B0
constexpr float kATan7 = std::bit_cast<float>(0x3E072044u);   // 0x820481B4
constexpr float kATan9 = std::bit_cast<float>(0x3DA1CAAAu);   // 0x820481B8
constexpr float kATan11 = std::bit_cast<float>(0x3D07995Fu);  // 0x820481BC
constexpr float kATan13 = std::bit_cast<float>(0x3BDA2DC8u);  // 0x820481AC

// The arcsine series, asin(s) = s * (k1 + k3 z + k5 z^2 + k7 z^3 + k9 z^4) with z = s^2 (0x820481C0 to 0x820481D0).
constexpr float kASin1 = std::bit_cast<float>(0x3F800004u);  // 0x820481C4
constexpr float kASin3 = std::bit_cast<float>(0x3E2AA19Fu);  // 0x820481C8
constexpr float kASin5 = std::bit_cast<float>(0x3D9B205Au);  // 0x820481CC
constexpr float kASin7 = std::bit_cast<float>(0x3D1C91EFu);  // 0x820481D0
constexpr float kASin9 = std::bit_cast<float>(0x3D59C381u);  // 0x820481C0

// fsel in double: `on_not_negative` when `test` is zero or more, else `otherwise` (a NaN test picks `otherwise`).
double SelectDouble(double test, double on_not_negative, double otherwise) {
  return test >= 0.0 ? on_not_negative : otherwise;
}

// A magnitude less a number of half turns, in two parts of pi: the high part has bits to spare, so its product is exact.
double LessHalfTurns(double magnitude, double half_turns) {
  return (magnitude - kPiHigh * half_turns) - kPiLow * half_turns;
}

// sin(r) for r reduced to -pi/2..pi/2, in double.
double SinSeries(double r) {
  const double z = r * r;
  double series = kSinSeries[0];
  for (int term = 1; term < 8; ++term) {
    series = series * z + kSinSeries[term];
  }
  return (series * z + kPositive) * r;
}

// atan(t) / t for z = t^2, t in -1..1.
float ATanSeries(float z) {
  float series = fpu::MulSub(z, kATan13, kATan11);
  series = fpu::MulAdd(series, z, kATan9);
  series = fpu::MulSub(series, z, kATan7);
  series = fpu::MulAdd(series, z, kATan5);
  series = fpu::MulSub(series, z, kATan3);
  return fpu::MulAdd(series, z, kATan1);
}

// asin(s) / s for z = s^2, s in -0.5..0.5.
float ASinSeries(float z) {
  float series = fpu::MulAdd(z, kASin9, kASin7);
  series = fpu::MulAdd(series, z, kASin5);
  series = fpu::MulAdd(series, z, kASin3);
  return fpu::MulAdd(series, z, kASin1);
}

}  // namespace

// mathSin(angle): the sine of the angle in radians, worked out in double: the magnitude is reduced by the nearest
// multiple of pi, in two parts of pi, and the sign put back after. A zero angle gives itself (so -0 stays -0); past
// 220000000 either way the result is a NaN.
float mathSin(double angle) {
  const double magnitude = std::fabs(angle);
  const double half_turns = static_cast<double>(fpu::ConvertToInt64(kInversePi * magnitude));
  const double sign = SelectDouble(angle, kPositive, kNegative);
  const double reduced = LessHalfTurns(magnitude, half_turns);
  double sine = SinSeries(reduced);
  if (fpu::ConvertToInt64TowardZero(half_turns) & 1) {
    sine = -sine;
  }
  if (magnitude == 0.0) {
    return static_cast<float>(angle);
  }
  return static_cast<float>(SelectDouble(magnitude - kLargestAngle, kOutOfRange, sine * sign));
}
DETIP_NATIVE(rex_math_mathSin_8292A588, mathSin);

// mathCos(angle): the cosine of the angle in radians, as mathSin of the magnitude reduced by the nearest multiple of
// pi less a half. Past 220000000 either way the result is a NaN.
float mathCos(double angle) {
  const double magnitude = std::fabs(angle);
  const double half_turns = static_cast<double>(fpu::ConvertToInt64(kInversePi * magnitude));
  const double reduced = LessHalfTurns(magnitude, half_turns - kHalfTurn);
  double cosine = SinSeries(reduced);
  if (fpu::ConvertToInt64TowardZero(half_turns) & 1) {
    cosine = -cosine;
  }
  return static_cast<float>(SelectDouble(magnitude - kLargestAngle, kOutOfRange, cosine));
}
DETIP_NATIVE(sub_8292A4A0, mathCos);

// Stage 1 not verified yet.
// mathATan(x) (name proposed): the arctangent of x in radians. Outside -1..1 it works on 1 / x and takes the result
// from +-pi/2. A NaN goes down the series and comes out a NaN.
float mathATan(float x) {
  const float squared = x * x;
  if (!(squared > kOne)) {
    return ATanSeries(squared) * x;
  }
  const float inverse = kOne / x;
  const float series = ATanSeries(inverse * inverse);
  if (x > kOne) {
    return fpu::NegMulSub(series, inverse, kHalfPi);
  }
  return fpu::NegMulAdd(series, inverse, kHalfPi);
}
DETIP_NATIVE(sub_8292A148, mathATan);

// mathATan2(y, x): the angle of (x, y) in radians, -pi..pi. Both zero gives 0. The series runs on the smaller over the
// larger magnitude, then the quadrant is put back from the signs (a NaN counts as not negative).
float mathATan2(float y, float x) {
  if (y == kZero && x == kZero) {
    return kZero;
  }
  const float abs_y = std::fabs(y);
  const float abs_x = std::fabs(x);
  float angle;
  if (abs_x > abs_y) {
    const float ratio = abs_y / abs_x;
    angle = ATanSeries(ratio * ratio) * ratio;
  } else {
    const float ratio = abs_x / abs_y;
    angle = fpu::NegMulSub(ATanSeries(ratio * ratio), ratio, kHalfPi);
  }
  if (x < kZero) {
    return y < kZero ? angle - kPi : kPi - angle;
  }
  return y < kZero ? -angle : angle;
}
DETIP_NATIVE(rex_math_mathATan2_8292A6A0, mathATan2);

// mlTrigASin(s): the arcsine of s in radians. Above 1 it is pi/2 and below -1 it is -pi/2; past a half either way it
// works from sqrt((1 -+ s) / 2). A NaN goes down the series and comes out a NaN.
float mlTrigASin(float s) {
  if (s > kOne) {
    return kHalfPi;
  }
  if (s < kMinusOne) {
    return kMinusHalfPi;
  }
  const float squared = s * s;
  if (!(squared > kQuarter)) {
    return ASinSeries(squared) * s;
  }
  if (s > kHalf) {
    const float half_rest = kHalf - s * kHalf;
    const float root = std::sqrt(half_rest);
    return kHalfPi - root * ASinSeries(half_rest) * kTwo;
  }
  const float half_rest = (s + kOne) * kHalf;
  const float root = std::sqrt(half_rest);
  return root * ASinSeries(half_rest) * kTwo - kHalfPi;
}
DETIP_NATIVE(sub_8292A370, mlTrigASin);

// mlTrigACos(c) (name proposed): the arccosine of c in radians, on the arcsine series. Above 1 it is 0 and below -1 it
// is pi. A NaN goes down the series and comes out a NaN.
float mlTrigACos(float c) {
  if (c > kOne) {
    return kZero;
  }
  if (c < kMinusOne) {
    return kPi;
  }
  const float squared = c * c;
  if (!(squared > kQuarter)) {
    return fpu::NegMulSub(ASinSeries(squared), c, kHalfPi);
  }
  if (c > kHalf) {
    const float half_rest = kHalf - c * kHalf;
    const float root = std::sqrt(half_rest);
    return root * ASinSeries(half_rest) * kTwo;
  }
  const float half_rest = (c + kOne) * kHalf;
  const float root = std::sqrt(half_rest);
  return kPi - root * ASinSeries(half_rest) * kTwo;
}
DETIP_NATIVE(sub_8292A240, mlTrigACos);

}  // namespace detip::native::math

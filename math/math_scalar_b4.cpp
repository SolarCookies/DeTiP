// math_scalar_b4, native: single values of the math library, the small helpers next to the trigonometry.

#include "math/math_scalar_b4.h"

#include <cmath>
#include <cstdint>

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::math {

namespace fpu = ml::fpu;

namespace {

constexpr float kOne = 1.0f;               // 0x82000AB0
constexpr double kNoFraction = 8388608.0;  // 0x8203A6EC, a float: 2^23, from which every float is whole

}  // namespace

// mathSqrt(value) (name proposed): the square root of the double value, rounded to float.
float mathSqrt(double value) {
  return static_cast<float>(std::sqrt(value));
}
DETIP_NATIVE(sub_8292A238, mathSqrt);

// mathAbs(value) (name proposed): value with its sign bit cleared, so a NaN keeps its payload.
double mathAbs(double value) {
  return std::fabs(value);
}
DETIP_NATIVE(sub_8292A698, mathAbs);

// mathAbsInt(value) (name proposed): the magnitude of a 32 bit integer; INT32_MIN stays INT32_MIN.
int32_t mathAbsInt(int32_t value) {
  const uint32_t sign = static_cast<uint32_t>(value >> 31);
  return static_cast<int32_t>((static_cast<uint32_t>(value) ^ sign) - sign);
}
DETIP_NATIVE(sub_8292A138, mathAbsInt);

// mathCeil(value) (name proposed): the smallest whole number not below value, as a float. From 2^23 up in magnitude,
// and for a NaN, the value comes back as it is (as the double it was).
double mathCeil(double value) {
  if (!(std::fabs(value) < kNoFraction)) {
    return value;
  }
  const float whole = static_cast<float>(fpu::ConvertToInt32TowardZero(value));
  if (value < 0.0 || value == whole) {
    return whole;
  }
  return whole + kOne;
}
DETIP_NATIVE(sub_8292A7A8, mathCeil);

}  // namespace detip::native::math

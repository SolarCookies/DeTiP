// math_angle, native: angles.

#include "math/math_angle.h"

#include <bit>
#include <cstdint>

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::math {

namespace fpu = ml::fpu;

namespace {

constexpr float kInverseTwoPi = std::bit_cast<float>(0x3E22F983u);              // 0x8216114C: 1 / 2pi as a float
constexpr double kTwoPi = std::bit_cast<double>(UINT64_C(0x401921FB60000000));  // 0x821612B0: the float 2pi, widened

}  // namespace

// mathWrapAngle(angle): the angle in radians wrapped to -pi..pi, by taking the nearest whole number of turns away. The
// subtraction and the scale back are in double, then rounded to float. Unlike the inlined wraps of ml, the whole turns
// are not rounded to float first.
float mathWrapAngle(float angle) {
  const float turns = angle * kInverseTwoPi;
  const double whole_turns = static_cast<double>(fpu::ConvertToInt64(turns));
  return static_cast<float>((static_cast<double>(turns) - whole_turns) * kTwoPi);
}
DETIP_NATIVE(sub_8292B7E0, mathWrapAngle);

}  // namespace detip::native::math

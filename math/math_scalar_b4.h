#pragma once

// math_scalar_b4, native: single values of the math library, the small helpers next to the trigonometry.

#include <cstdint>

namespace detip::native::math {

float mathSqrt(double value);
double mathAbs(double value);
int32_t mathAbsInt(int32_t value);
double mathCeil(double value);

}  // namespace detip::native::math

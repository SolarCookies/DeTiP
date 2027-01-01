#pragma once

// math_scalar, native: single values of the math library, and sine and cosine together.

namespace detip::native::math {

float mathInvSqrt(float value);
float mathRecip(float value);
bool mathIsNearZero(float value);
void mathSinCos(double angle, float* sin_out, float* cos_out);

}  // namespace detip::native::math

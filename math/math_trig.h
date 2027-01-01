#pragma once

// math_trig, native: trigonometry. Sine and cosine work in double from a double angle; the inverse functions work in
// float on short polynomial series.

namespace detip::native::math {

float mathSin(double angle);
float mathCos(double angle);
float mathATan(float x);
float mathATan2(float y, float x);
float mlTrigASin(float s);
float mlTrigACos(float c);

}  // namespace detip::native::math

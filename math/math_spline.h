#pragma once

// math_spline, native: splines.

#include <cstdint>

namespace detip::native::math {

void mathCatmullRomU32(const uint32_t* keys, float t, float scale, float bias, float* out);

}  // namespace detip::native::math

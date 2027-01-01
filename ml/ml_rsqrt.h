#pragma once

// ml_rsqrt, native: the inverse square root the vector code scales with.

#include <bit>
#include <cmath>

namespace detip::native::ml {

// What the original's bit level guess and Newton steps make of 0: large, but finite, so a zero vector scaled by it
// stays zero, where an infinity would turn it into NaNs.
inline constexpr float kInvSqrtOfZero = std::bit_cast<float>(0x602BD3B3u);  // about 4.95e19

// mlFastInvSqrt(value): 1 / sqrt(value), for sums of squares: none is negative.
inline float mlFastInvSqrt(float value) {
  return value == 0.0f ? kInvSqrtOfZero : 1.0f / std::sqrt(value);
}

}  // namespace detip::native::ml

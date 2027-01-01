#pragma once

// The C library's float functions with the same result on every system. Each system's library rounds the last bit of its own
// float versions its own way: Windows' and Linux's sine differ in one value of a hundred, which was enough for a replay
// recorded on one to differ on the other. Their double versions are so close to the true value that rounded to float they agree.
//
// Anything whose result ends up in the game's state takes these. What is only drawn or heard may take the library's.

#include <cmath>

namespace detip::native::libm {

inline float Sin(float angle) {
  return static_cast<float>(std::sin(static_cast<double>(angle)));
}

inline float Cos(float angle) {
  return static_cast<float>(std::cos(static_cast<double>(angle)));
}

inline float Tan(float angle) {
  return static_cast<float>(std::tan(static_cast<double>(angle)));
}

inline float ACos(float cosine) {
  return static_cast<float>(std::acos(static_cast<double>(cosine)));
}

inline float Pow(float base, float exponent) {
  return static_cast<float>(std::pow(static_cast<double>(base), static_cast<double>(exponent)));
}

}  // namespace detip::native::libm

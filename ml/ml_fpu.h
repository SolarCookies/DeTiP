#pragma once

// ml, the maths library, native (stage 2): the PowerPC float operations plain C++ does not already match, on host
// floats, so a native version keeps the arithmetic of its decompiled function bit for bit.
//
// A single precision add, subtract, multiply, divide or square root on floats is already exact. The fused forms (fmadds
// and its family) are one multiply add in double rounded to float once, fsel and the integer conversions have their own
// NaN and range rules: these cover them, as the float support of stage 1 does for it. Contraction stays off so the
// compiler never fuses a multiply and an add the original kept apart.
//
// The guest's flush to zero switch (ppc::ScalarFloatMode) has no native counterpart: host code runs with denormals on.

#include <cmath>
#include <cstdint>

#pragma clang fp contract(off)

namespace detip::native::ml::fpu {

// fmadds: a * b + c, fused in double, rounded to float.
inline float MulAdd(float a, float b, float c) {
  return static_cast<float>(std::fma(static_cast<double>(a), static_cast<double>(b), static_cast<double>(c)));
}

// fmsubs: a * b - c, fused in double, rounded to float.
inline float MulSub(float a, float b, float c) {
  return static_cast<float>(std::fma(static_cast<double>(a), static_cast<double>(b), -static_cast<double>(c)));
}

// fnmadds: -(a * b + c), fused in double, rounded to float.
inline float NegMulAdd(float a, float b, float c) {
  return static_cast<float>(-std::fma(static_cast<double>(a), static_cast<double>(b), static_cast<double>(c)));
}

// fnmsubs: -(a * b - c), fused in double, rounded to float.
inline float NegMulSub(float a, float b, float c) {
  return static_cast<float>(-std::fma(static_cast<double>(a), static_cast<double>(b), -static_cast<double>(c)));
}

// fsel: `on_not_negative` when `test` is zero or more, else `otherwise` (a NaN test picks `otherwise`).
inline float Select(float test, float on_not_negative, float otherwise) {
  return test >= 0.0f ? on_not_negative : otherwise;
}

// fctiwz: a double to a 32 bit integer, toward zero. A NaN and a value below the range give INT32_MIN, a value at or
// above INT32_MAX gives INT32_MAX.
inline int32_t ConvertToInt32TowardZero(double value) {
  if (std::isnan(value)) {
    return INT32_MIN;
  }
  if (value >= static_cast<double>(INT32_MAX)) {
    return INT32_MAX;
  }
  if (value <= -2147483649.0) {
    return INT32_MIN;
  }
  return static_cast<int32_t>(value);
}

// fctidz: a double to a 64 bit integer, toward zero. A NaN and a value below the range give INT64_MIN, a value above
// it INT64_MAX, and exactly 2^63 gives INT64_MIN.
inline int64_t ConvertToInt64TowardZero(double value) {
  constexpr double kTwoTo63 = 9223372036854775808.0;
  if (std::isnan(value)) {
    return INT64_MIN;
  }
  if (value > kTwoTo63) {
    return INT64_MAX;
  }
  if (value >= kTwoTo63 || value < -kTwoTo63) {
    return INT64_MIN;
  }
  return static_cast<int64_t>(value);
}

// fctid: a double to a 64 bit integer, rounding to nearest even. Out of range as fctidz.
inline int64_t ConvertToInt64(double value) {
  constexpr double kTwoTo63 = 9223372036854775808.0;
  if (std::isnan(value)) {
    return INT64_MIN;
  }
  if (value > kTwoTo63) {
    return INT64_MAX;
  }
  if (value >= kTwoTo63 || value < -kTwoTo63) {
    return INT64_MIN;
  }
  return static_cast<int64_t>(std::nearbyint(value));
}

}  // namespace detip::native::ml::fpu

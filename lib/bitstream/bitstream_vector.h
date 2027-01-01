#pragma once

// bitstream, native: the VMX arithmetic of the codec's vector decoders, lane by lane in the guest's element order (x, y,
// z, w), as the generated code works it: a multiply add is a multiply rounded then an add (the generated code's
// vmaddfp and vnmsubfp), a dot product sums its products pairwise from w down, ((w + z) + (y + x)), with the lanes left
// out as +0, and a reciprocal square root estimate is 1 / sqrt. The guest's denormal flush (VSCR[NJ]) is not modelled.

#include <cmath>
#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::bitstream::vmx {

using ml::mlQuat;

inline float Lane(const mlQuat& v, int i) {
  return i == 0 ? v.x : (i == 1 ? v.y : (i == 2 ? v.z : v.w));
}

inline float& Lane(mlQuat& v, int i) {
  return i == 0 ? v.x : (i == 1 ? v.y : (i == 2 ? v.z : v.w));
}

inline mlQuat Splat(float value) {
  return {value, value, value, value};
}

template <typename Op>
mlQuat Map(const mlQuat& a, const mlQuat& b, Op op) {
  return {op(a.x, b.x), op(a.y, b.y), op(a.z, b.z), op(a.w, b.w)};
}

inline mlQuat Add(const mlQuat& a, const mlQuat& b) {
  return Map(a, b, [](float p, float q) { return p + q; });
}

inline mlQuat Sub(const mlQuat& a, const mlQuat& b) {
  return Map(a, b, [](float p, float q) { return p - q; });
}

inline mlQuat Mul(const mlQuat& a, const mlQuat& b) {
  return Map(a, b, [](float p, float q) { return p * q; });
}

// vmaddfp: a * b + c.
inline mlQuat MulAdd(const mlQuat& a, const mlQuat& b, const mlQuat& c) {
  return Add(Mul(a, b), c);
}

// The dot product of the lanes in mask (bit i for lane i).
inline float Dot(const mlQuat& a, const mlQuat& b, uint32_t mask) {
  float p[4];
  for (int i = 0; i < 4; ++i) {
    p[i] = (mask & (1u << i)) != 0 ? Lane(a, i) * Lane(b, i) : 0.0f;
  }
  return (p[3] + p[2]) + (p[1] + p[0]);
}

inline constexpr uint32_t kXYZ = 7;
inline constexpr uint32_t kXYZW = 15;

// The reciprocal square root refined once, est + est * -((value * 0.5) * est^2 - 0.5), and the estimate's square.
struct Rsqrt {
  float estimate;
  float estimateSquared;
  float step;
};

inline Rsqrt RefinedRsqrt(float value) {
  const float half = 0.5f;
  const float estimate = 1.0f / std::sqrt(value);
  const float halfValue = value * half;
  const float estimateSquared = estimate * estimate;
  const float step = -((halfValue * estimateSquared) - half);
  return {estimate * step + estimate, estimateSquared, step};
}

// A quaternion normalised as the interpolators do it: times its refined reciprocal length, or its squared length
// itself in every lane where that is 0.
inline mlQuat Normalize(const mlQuat& quat) {
  const float length = Dot(quat, quat, kXYZW);
  if (length == 0.0f) {
    return Splat(length);
  }
  return Mul(quat, Splat(RefinedRsqrt(length).estimate));
}

// The rotation's w from x, y and z as the joint decoders rebuild it: s = max(1 - (x^2 + y^2 + z^2), 0) (0 for a NaN),
// w = s times its refined reciprocal square root (s itself when exactly one of the estimate and the step is a NaN),
// times s again, and s where s is 0.
inline mlQuat WithRebuiltW(const mlQuat& quat) {
  float square = 1.0f - Dot(quat, quat, kXYZ);
  square = square > 0.0f ? square : 0.0f;
  const float estimate = 1.0f / std::sqrt(square);
  const Rsqrt refined = RefinedRsqrt(square);
  float w = square * refined.estimate;
  if (std::isnan(refined.step) != std::isnan(estimate)) {
    w = square;
  }
  w = w * square;
  if (square == 0.0f) {
    w = square;
  }
  return {quat.x, quat.y, quat.z, w};
}

}  // namespace detip::native::bitstream::vmx

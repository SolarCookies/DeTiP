#pragma once

// skeleton, native: the VMX128 operations the skeleton library's blends and matrix builders use, on host floats, each
// as the generated code (and so stage 1) does it, so the native versions keep their arithmetic bit for bit.
//
// A Vec holds its floats in guest element order: e[0] is a quaternion's x or a matrix row's first column. The generated
// code holds a register with guest element 3 in its host lane 0, and its shuffles, blends and dot products work on
// those host lanes; Lane() reads that order, so every immediate below is copied from stage 1 as it is. The flush to
// zero mode (VSCR[NJ]) has no counterpart here: host code runs with denormals on.

#include <bit>
#include <cmath>
#include <cstdint>

#include "ml/ml_fpu.h"

namespace detip::native::skeleton::vmx {

struct Vec {
  float e[4];
};

// Host lane `lane` of the generated code's register: guest element 3 - lane.
inline float Lane(const Vec& v, int lane) {
  return v.e[3 - lane];
}

inline void SetLane(Vec& v, int lane, float value) {
  v.e[3 - lane] = value;
}

// lvx and stvx on an aligned address (the caller's buffers are 16 byte aligned).
inline Vec Load(const float* p) {
  return {{p[0], p[1], p[2], p[3]}};
}

inline void Store(float* p, const Vec& v) {
  for (int i = 0; i < 4; ++i) {
    p[i] = v.e[i];
  }
}

inline Vec Splat(float value) {
  return {{value, value, value, value}};
}

inline Vec SplatBits(uint32_t bits) {
  return Splat(std::bit_cast<float>(bits));
}

inline Vec Add(const Vec& a, const Vec& b) {
  return {{a.e[0] + b.e[0], a.e[1] + b.e[1], a.e[2] + b.e[2], a.e[3] + b.e[3]}};
}

inline Vec Sub(const Vec& a, const Vec& b) {
  return {{a.e[0] - b.e[0], a.e[1] - b.e[1], a.e[2] - b.e[2], a.e[3] - b.e[3]}};
}

inline Vec Mul(const Vec& a, const Vec& b) {
  return {{a.e[0] * b.e[0], a.e[1] * b.e[1], a.e[2] * b.e[2], a.e[3] * b.e[3]}};
}

// vmaddfp as the generated code does it: a * b, rounded, plus c (not fused).
inline Vec MulAdd(const Vec& a, const Vec& b, const Vec& c) {
  return Add(Mul(a, b), c);
}

inline Vec Negate(const Vec& a) {
  return {{-a.e[0], -a.e[1], -a.e[2], -a.e[3]}};
}

// vsel: the bits of `when_clear` where mask is clear, of `when_set` where it is set.
inline Vec Select(const Vec& when_clear, const Vec& when_set, const Vec& mask) {
  Vec out;
  for (int i = 0; i < 4; ++i) {
    const uint32_t bits = std::bit_cast<uint32_t>(mask.e[i]);
    out.e[i] = std::bit_cast<float>((std::bit_cast<uint32_t>(when_clear.e[i]) & ~bits) | (std::bit_cast<uint32_t>(when_set.e[i]) & bits));
  }
  return out;
}

// vcmpgefp: all ones where a >= b (never for a NaN), else zero.
inline Vec CompareGE(const Vec& a, const Vec& b) {
  Vec out;
  for (int i = 0; i < 4; ++i) {
    out.e[i] = std::bit_cast<float>(a.e[i] >= b.e[i] ? 0xFFFFFFFFu : 0u);
  }
  return out;
}

// vminfp as the generated code does it (minps): a where a < b, else b, so a NaN in either gives b.
inline Vec Min(const Vec& a, const Vec& b) {
  Vec out;
  for (int i = 0; i < 4; ++i) {
    out.e[i] = a.e[i] < b.e[i] ? a.e[i] : b.e[i];
  }
  return out;
}

// vrefp as the generated code does it: 1 / value.
inline Vec Reciprocal(const Vec& value) {
  return {{1.0f / value.e[0], 1.0f / value.e[1], 1.0f / value.e[2], 1.0f / value.e[3]}};
}

// vrsqrtefp as the generated code does it: 1 / sqrt(value).
inline Vec ReciprocalSqrt(const Vec& value) {
  Vec out;
  for (int i = 0; i < 4; ++i) {
    out.e[i] = 1.0f / std::sqrt(value.e[i]);
  }
  return out;
}

// vmsum4fp as the generated code does it (dpps over every lane): the products of host lanes 0 and 1 added, those of
// lanes 2 and 3 added, then the two sums, in every element.
inline Vec Dot4(const Vec& a, const Vec& b) {
  const float sum01 = Lane(a, 0) * Lane(b, 0) + Lane(a, 1) * Lane(b, 1);
  const float sum23 = Lane(a, 2) * Lane(b, 2) + Lane(a, 3) * Lane(b, 3);
  return Splat(sum01 + sum23);
}

// vspltw and vpermwi as the generated code does them (pshufd): host lane i takes host lane (order >> 2i) & 3.
template <int order>
Vec PermuteWords(const Vec& v) {
  Vec out;
  for (int lane = 0; lane < 4; ++lane) {
    SetLane(out, lane, Lane(v, (order >> (2 * lane)) & 3));
  }
  return out;
}

// blendps: host lane i from b where bit i of mask is set, else from a.
template <int mask>
Vec BlendLanes(const Vec& a, const Vec& b) {
  Vec out;
  for (int lane = 0; lane < 4; ++lane) {
    SetLane(out, lane, ((mask >> lane) & 1) != 0 ? Lane(b, lane) : Lane(a, lane));
  }
  return out;
}

// vrlimi as the generated code does it: the host lanes of `mask` taken from source permuted by `rotate`, the rest kept.
template <int mask, int rotate>
Vec RotateInsert(const Vec& target, const Vec& source) {
  return BlendLanes<mask>(target, PermuteWords<rotate>(source));
}

// vsldoi by 8 bytes: a's last two elements, then b's first two.
inline Vec ShiftPairLeft8(const Vec& a, const Vec& b) {
  return {{a.e[2], a.e[3], b.e[0], b.e[1]}};
}

// vmrghw: a's and b's first two elements, interleaved.
inline Vec MergeHigh(const Vec& a, const Vec& b) {
  return {{a.e[0], b.e[0], a.e[1], b.e[1]}};
}

// vmrglw: a's and b's last two elements, interleaved.
inline Vec MergeLow(const Vec& a, const Vec& b) {
  return {{a.e[2], b.e[2], a.e[3], b.e[3]}};
}

}  // namespace detip::native::skeleton::vmx

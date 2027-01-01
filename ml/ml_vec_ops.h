#pragma once

// ml_vec_ops, native: arithmetic on whole vectors, so that code can say what it does to a point and not to its x, y and
// z in turn. Not from the original, which had only functions with a destination (mathVecAdd and the like).
//
// Free functions, so mlVec stays the plain aggregate that is saved, sent and laid out as the original's. Every one works
// on each component by itself with single precision arithmetic: a + b * t gives the bits that the three lines written
// out by hand give.

#include <algorithm>
#include <cmath>

#include "ml/ml_types.h"

namespace detip::native::ml {

constexpr mlVec operator+(const mlVec& a, const mlVec& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr mlVec operator-(const mlVec& a, const mlVec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr mlVec operator-(const mlVec& v) { return {-v.x, -v.y, -v.z}; }
constexpr mlVec operator*(const mlVec& v, float scale) { return {v.x * scale, v.y * scale, v.z * scale}; }
constexpr mlVec operator/(const mlVec& v, float divisor) { return {v.x / divisor, v.y / divisor, v.z / divisor}; }

constexpr mlVec& operator+=(mlVec& a, const mlVec& b) { return a = a + b; }
constexpr mlVec& operator-=(mlVec& a, const mlVec& b) { return a = a - b; }
constexpr mlVec& operator*=(mlVec& v, float scale) { return v = v * scale; }
constexpr mlVec& operator/=(mlVec& v, float divisor) { return v = v / divisor; }

constexpr float Dot(const mlVec& a, const mlVec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr mlVec Cross(const mlVec& a, const mlVec& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

constexpr float LengthSq(const mlVec& v) { return Dot(v, v); }
inline float Length(const mlVec& v) { return std::sqrt(LengthSq(v)); }
constexpr float DistanceSq(const mlVec& a, const mlVec& b) { return LengthSq(a - b); }
inline float Distance(const mlVec& a, const mlVec& b) { return Length(a - b); }

// On the ground, whatever the heights are.
constexpr float LengthSqXZ(const mlVec& v) { return v.x * v.x + v.z * v.z; }
inline float LengthXZ(const mlVec& v) { return std::sqrt(LengthSqXZ(v)); }
constexpr float DistanceSqXZ(const mlVec& a, const mlVec& b) { return LengthSqXZ(a - b); }
inline float DistanceXZ(const mlVec& a, const mlVec& b) { return std::sqrt(DistanceSqXZ(a, b)); }

// The smaller and the larger of two vectors' numbers, one by one: the corners of the box around both.
constexpr mlVec Min(const mlVec& a, const mlVec& b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
constexpr mlVec Max(const mlVec& a, const mlVec& b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

// The point a share t of the way from a to b.
constexpr float Lerp(float a, float b, float t) { return a + (b - a) * t; }
constexpr mlVec Lerp(const mlVec& a, const mlVec& b, float t) { return a + (b - a) * t; }

// The first three numbers of a row of m: 0 to 2 are the axes, 3 is where it moves the origin to.
constexpr mlVec Row(const mlMtx44& m, int row) { return {m.m[row][0], m.m[row][1], m.m[row][2]}; }

// A row vector by a matrix: a direction, which the matrix only turns and scales, and a point, which it moves too.
constexpr mlVec TransformVector(const mlVec& v, const mlMtx44& m) { return Row(m, 0) * v.x + Row(m, 1) * v.y + Row(m, 2) * v.z; }
constexpr mlVec TransformPoint(const mlVec& v, const mlMtx44& m) { return TransformVector(v, m) + Row(m, 3); }

}  // namespace detip::native::ml

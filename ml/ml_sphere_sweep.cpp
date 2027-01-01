// ml_sphere_sweep, native: a moving sphere against a triangle.
//
// The original runs vector code.

#include "ml/ml_sphere_sweep.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

namespace {

constexpr float kParallel = std::bit_cast<float>(0x3456BF95u);  // 2e-7, 0x82161288: the least determinant or quadratic term taken

// XMVector3Normalize, inlined: v at length 1, zero where it is zero.
mlVec Normalize3(const mlVec& v) {
  const float lengthSquared = LengthSq(v);
  return lengthSquared == 0.0f ? mlVec{} : v / std::sqrt(lengthSquared);
}

// Within [0, 1] as the original tests it: neither below 0 nor above 1, so a NaN passes.
bool WithinUnit(float value) {
  return !(value < 0.0f) && !(value > 1.0f);
}

// The time the sphere first touches, from the quadratic a t^2 + b t + c = 0 by its discriminant b^2 - 4ac: none when
// that is not above 0 or a is too small; else the smaller root when within [0, 1], else the larger when within it.
bool FirstTouch(float a, float b, float discriminant, float& time) {
  if (!(discriminant > 0.0f) || !(std::fabs(a) > kParallel)) {
    return false;
  }
  const float root = std::sqrt(discriminant);
  const float inverse = 1.0f / (a * 2.0f);
  const float rootPlus = (root - b) * inverse;
  const float rootMinus = (-b - root) * inverse;
  const float smaller = std::min(rootPlus, rootMinus);
  const float larger = std::max(rootMinus, rootPlus);
  if (WithinUnit(smaller)) {
    time = smaller;
    return true;
  }
  if (WithinUnit(larger)) {
    time = larger;
    return true;
  }
  return false;
}

// meIntersectMovingSphereWithLineSegmentVMX, inlined: the sphere against the segment start + s * edge (s in [0, 1]).
// On a touch, time and the vector from the touched point to the sphere's centre then.
bool SweepEdge(const SphereSweep& sweep, const mlVec& start, const mlVec& edge, float pathSquared, float& time, mlVec& toCentre) {
  const float edgePath = Dot(edge, sweep.path);
  const float edgeSquared = LengthSq(edge);
  const float a = edgePath * edgePath - pathSquared * edgeSquared;
  if (std::fabs(a) < kParallel) {
    return false;  // the path runs along the edge
  }
  const mlVec offset = sweep.from - start;
  const float offsetSquared = LengthSq(offset);
  const float pathOffset = Dot(sweep.path, offset);
  const float edgeOffset = Dot(edge, offset);
  const float edgeRadius = edgeSquared * sweep.radius;
  const float c = edgeRadius * sweep.radius + edgeOffset * edgeOffset - offsetSquared * edgeSquared;
  const float b = (edgeOffset * edgePath - pathOffset * edgeSquared) * 2.0f;
  const float discriminant = b * b - c * a * 4.0f;
  float t;
  if (!FirstTouch(a, b, discriminant, t)) {
    return false;
  }
  const float s = (edgeOffset + edgePath * t) / edgeSquared;
  if (!WithinUnit(s)) {
    return false;
  }
  const mlVec point = start + edge * s;
  const mlVec centre = sweep.from + sweep.path * t;
  toCentre = centre - point;
  time = t;
  return true;
}

// meIntersectMovingSphereWithVertexVMX, inlined: the sphere against one corner.
bool SweepVertex(const SphereSweep& sweep, const mlVec& vertex, float pathSquared, float& time, mlVec& toCentre) {
  const mlVec offset = sweep.from - vertex;
  const float offsetSquared = LengthSq(offset);
  const float offsetPath = Dot(offset, sweep.path);
  const float radiusSquared = sweep.radius * sweep.radius;
  const float c = offsetSquared - radiusSquared;
  const float b = offsetPath * 2.0f;
  const float discriminant = b * b - c * pathSquared * 4.0f;
  float t;
  if (!FirstTouch(pathSquared, b, discriminant, t)) {
    return false;
  }
  const mlVec centre = sweep.from + sweep.path * t;
  toCentre = centre - vertex;
  time = t;
  return true;
}

}  // namespace

bool SweepSphereTriangle(const SphereSweep& sweep, const mlVec& a, const mlVec& b, const mlVec& c, float* time, mlVec* normal) {
  const mlVec ab = b - a;
  const mlVec ac = c - a;
  const mlVec faceNormal = Cross(ab, ac);
  const float approach = Dot(faceNormal, sweep.path);
  if (approach > 0.0f) {
    return false;
  }

  const mlVec unit = Normalize3(faceNormal);
  if (approach < 0.0f) {
    // Moller and Trumbore from the leading point, as the moving point test does it.
    const mlVec p = Cross(sweep.path, ac);
    const float determinant = Dot(ab, p);
    if (!(determinant < kParallel)) {
      const mlVec leading = sweep.from - unit * sweep.radius;
      const mlVec offset = leading - a;
      const float u = Dot(offset, p);
      const mlVec q = Cross(offset, ab);
      const float along = Dot(ac, q);
      const float v = Dot(sweep.path, q);
      const float t = along / determinant;
      *time = t;
      if (!(u < 0.0f) && !(v < 0.0f) && !(v + u > determinant) && WithinUnit(t)) {
        *normal = unit;
        return true;
      }
    }
  }

  const float pathSquared = LengthSq(sweep.path);
  bool touched = false;
  const auto offer = [&](float contactTime, const mlVec& toCentre) {
    if (touched && !(contactTime < *time)) {
      return;
    }
    *time = contactTime;
    touched = true;
    *normal = toCentre * (1.0f / sweep.radius);
  };
  float contactTime;
  mlVec toCentre;
  if (SweepEdge(sweep, a, ab, pathSquared, contactTime, toCentre)) {
    offer(contactTime, toCentre);
  }
  if (SweepEdge(sweep, b, c - b, pathSquared, contactTime, toCentre)) {
    offer(contactTime, toCentre);
  }
  if (SweepEdge(sweep, c, a - c, pathSquared, contactTime, toCentre)) {
    offer(contactTime, toCentre);
  }
  for (const mlVec* corner : {&a, &b, &c}) {
    if (SweepVertex(sweep, *corner, pathSquared, contactTime, toCentre)) {
      offer(contactTime, toCentre);
    }
  }
  return touched;
}

}  // namespace detip::native::ml

// static, native: the intersection library's static tests: a point in a triangle (in 2D and projected from 3D), a sphere
// against a box, and a sphere against a triangle with the nearest feature.

#include <bit>
#include <cstdint>

#include "lib/intersect/intersect.h"
#include "math/math_scalar.h"
#include "math/math_scalar_b4.h"
#include "math/math_vec.h"
#include "core/native.h"

namespace detip::native::intersect {

namespace {

constexpr float kDegenerateNormal = std::bit_cast<float>(0x3727C5ACu);  // 0x821613DC: 1e-5, the smallest normal length squared

// The squared distance of c outside [lo, hi] along one axis.
float AxisDistanceSq(float c, float lo, float hi) {
  if (c < lo) {
    const float d = c - lo;
    return d * d;
  }
  if (c > hi) {
    const float d = c - hi;
    return d * d;
  }
  return 0.0f;
}

}  // namespace

// PtIn2DTri(ai, aj, bi, bj, xi, xj): 1 when x is inside the triangle (0, a, b) in 2D (either winding), else 0.
int32_t PtIn2DTri(float ai, float aj, float bi, float bj, float xi, float xj) {
  const float area = ai * bj - aj * bi;
  const float u = ai * xj - aj * xi;
  const float v = bj * xi - bi * xj;
  const float sum = v + u;
  if (area < 0.0f) {
    if (sum < area || u > 0.0f || v > 0.0f) {
      return 0;
    }
    return 1;
  }
  if (sum > area || u < 0.0f || v < 0.0f) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82936FB8, PtIn2DTri);

// intrStaticSphereAABB(sphCentre, sphRadius, aabbMin, aabbMax): 1 when the sphere touches the box (the distance not
// over the radius), else 0.
int32_t intrStaticSphereAABB(const mlVec* sphCentre, double sphRadius, const mlVec* aabbMin, const mlVec* aabbMax) {
  const float x = AxisDistanceSq(sphCentre->x, aabbMin->x, aabbMax->x);
  const float y = AxisDistanceSq(sphCentre->y, aabbMin->y, aabbMax->y);
  const float z = AxisDistanceSq(sphCentre->z, aabbMin->z, aabbMax->z);
  const float radius_sq = static_cast<float>(sphRadius * sphRadius);
  return (z + y) + x > radius_sq ? 0 : 1;
}
DETIP_NATIVE(sub_82937028, intrStaticSphereAABB);

// PtIn3DTri(point, e0, e1, triNormal): PtIn2DTri of the point and the edges projected onto the plane the normal is
// least along (dropping z, then x, else y).
int32_t PtIn3DTri(const mlVec* point, const mlVec* e0, const mlVec* e1, const mlVec* triNormal) {
  enum class Drop { kX, kY, kZ };
  Drop drop;
  const double ax = math::mathAbs(triNormal->x);
  const double ay = math::mathAbs(triNormal->y);
  if (ax > ay) {
    const double az = math::mathAbs(triNormal->z);
    drop = az > math::mathAbs(triNormal->x) ? Drop::kZ : Drop::kX;
  } else {
    const double az = math::mathAbs(triNormal->z);
    drop = az > math::mathAbs(triNormal->y) ? Drop::kZ : Drop::kY;
  }
  switch (drop) {
    case Drop::kZ:
      return PtIn2DTri(e0->x, e0->y, e1->x, e1->y, point->x, point->y);
    case Drop::kX:
      return PtIn2DTri(e0->y, e0->z, e1->y, e1->z, point->y, point->z);
    default:
      return PtIn2DTri(e0->x, e0->z, e1->x, e1->z, point->x, point->z);
  }
}
DETIP_NATIVE(sub_82937170, PtIn3DTri);

// intrStaticSphereTriangleNearestFeatureFast(sphCentre, sphRadius, triVertex0, triVertex1, triVertex2, feature): 1 with
// *feature the nearest point of the triangle within the sphere (a vertex, a point on an edge, or the centre projected
// into the face), else 0; also 0 for a degenerate triangle or one whose plane is out of reach.
int32_t intrStaticSphereTriangleNearestFeatureFast(const mlVec* sphCentre, double sphRadius, const mlVec* triVertex0, const mlVec* triVertex1, const mlVec* triVertex2, mlVec* feature) {
  mlVec edge0;   // v1 - v0
  mlVec edge1;   // v2 - v0
  mlVec centre;  // the centre from v0
  mlVec normal;
  mlVec offset;
  mlVec scaled;
  mlVec edge2;  // edge1 - edge0
  math::mathVecSub(triVertex1, triVertex0, &edge0);
  math::mathVecSub(triVertex2, triVertex0, &edge1);
  math::mathVecSub(sphCentre, triVertex0, &centre);
  math::mathVecCross(&edge0, &edge1, &normal);
  const float plane = math::mathVecDot(&normal, &centre);
  const float radius_sq = static_cast<float>(sphRadius * sphRadius);
  const float normal_sq = math::mathVecLengthSq(&normal);
  if (normal_sq < kDegenerateNormal) {
    return 0;
  }
  if (plane * plane > normal_sq * radius_sq) {
    return 0;
  }
  bool near_vertex1 = true;
  bool near_vertex2 = true;
  auto copy = [&](const mlVec* vertex) {
    math::mathVecCopy(vertex, feature);
    return 1;
  };
  // The point along an edge from its start: when the perpendicular from it to the centre is within the radius.
  auto on_edge = [&](const mlVec& edge, float along, float length_sq, const mlVec* start) {
    math::mathVecScale(&centre, &scaled, length_sq);
    math::mathVecScaleSub(&edge, &scaled, along, &offset);
    if (math::mathVecLengthSq(&offset) > length_sq * length_sq * radius_sq) {
      return false;
    }
    const float t = math::mathRecip(length_sq) * along;
    math::mathVecScaleAdd(&edge, start, t, feature);
    return true;
  };
  auto in_face = [&]() {
    const float t = -(plane / normal_sq);
    math::mathVecScaleAdd(&normal, &centre, t, &offset);
    if (PtIn3DTri(&offset, &edge0, &edge1, &normal) == 0) {
      return 0;
    }
    math::mathVecAdd(&offset, triVertex0, feature);
    return 1;
  };
  if (!(math::mathVecLengthSq(&centre) > radius_sq)) {
    return copy(triVertex0);
  }
  const float along0 = math::mathVecDot(&centre, &edge0);
  const float edge0_sq = math::mathVecLengthSq(&edge0);
  if (!(along0 < edge0_sq)) {
    near_vertex1 = false;
    if (!(math::mathVecDistSq(&edge0, &centre) > radius_sq)) {
      return copy(triVertex1);
    }
  } else if (along0 > 0.0f && on_edge(edge0, along0, edge0_sq, triVertex0)) {
    return 1;
  }
  const float along1 = math::mathVecDot(&centre, &edge1);
  const float edge1_sq = math::mathVecLengthSq(&edge1);
  if (!(along1 < edge1_sq)) {
    near_vertex2 = false;
    if (!(math::mathVecDistSq(&edge1, &centre) > radius_sq)) {
      return copy(triVertex2);
    }
  } else if (along1 > 0.0f && on_edge(edge1, along1, edge1_sq, triVertex0)) {
    return 1;
  }
  math::mathVecSub(&edge1, &edge0, &edge2);
  const float edge2_sq = math::mathVecLengthSq(&edge2);
  const float spread = along1 - along0;
  float along2 = spread + edge0_sq;
  along2 -= math::mathVecDot(&edge0, &edge1);
  if (!(along2 < edge2_sq)) {
    if (near_vertex2 && !(math::mathVecDistSq(&edge1, &centre) > radius_sq)) {
      return copy(triVertex2);
    }
    return in_face();
  }
  if (!(along2 < 0.0f)) {
    math::mathVecSub(&centre, &edge0, &scaled);
    math::mathVecScale(&scaled, &scaled, edge2_sq);
    math::mathVecScaleSub(&edge2, &scaled, along2, &offset);
    if (math::mathVecLengthSq(&offset) > edge2_sq * edge2_sq * radius_sq) {
      return in_face();
    }
    const float t = math::mathRecip(edge2_sq) * along2;
    math::mathVecScaleAdd(&edge2, triVertex1, t, feature);
    return 1;
  }
  if (near_vertex1 && !(math::mathVecDistSq(&edge0, &centre) > radius_sq)) {
    return copy(triVertex1);
  }
  return in_face();
}
DETIP_NATIVE(sub_82937238, intrStaticSphereTriangleNearestFeatureFast);

// intrStaticSphereTriangle(sphCentre, sphRadius, triVertex0, triVertex1, triVertex2): 1 when the sphere touches the
// triangle.
int32_t intrStaticSphereTriangle(const mlVec* sphCentre, double sphRadius, const mlVec* triVertex0, const mlVec* triVertex1, const mlVec* triVertex2) {
  mlVec feature;
  return intrStaticSphereTriangleNearestFeatureFast(sphCentre, sphRadius, triVertex0, triVertex1, triVertex2, &feature);
}
DETIP_NATIVE(sub_829375A0, intrStaticSphereTriangle);

}  // namespace detip::native::intersect

// ml_isect, native: intersection and containment tests (ranges, boxes, planes, frustums, lines and triangles).

#include "ml/ml_isect.h"

#include <bit>

#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

constexpr float kDetEpsilon = std::bit_cast<float>(0x3456BF95u);  // 0x82161288: 2e-7, the smallest determinant hit

}  // namespace

// stage 1 not verified yet
// mlIntInRange(value, min, end): whether min <= value < end, signed. Proposed name.
bool mlIntInRange(int32_t value, int32_t min, int32_t end) {
  return value >= min && value < end;
}
DETIP_NATIVE(sub_822443F8, mlIntInRange);

// mlRayHitPlane(normal, distance, origin, dir, t): whether the ray from origin along dir meets the plane
// normal . p = distance from its front side, with t the distance along dir in units of dir (0 for a dir along the
// plane). Fails when origin is behind the plane or the ray runs away from it. Proposed name.
bool mlRayHitPlane(const mlVec* normal, float distance, const mlVec* origin, const mlVec* dir, float* t) {
  const float height = Dot(*origin, *normal) - distance;
  if (height < 0.0f) {
    return false;
  }
  const float approach = -Dot(*dir, *normal);
  if (approach < height) {
    return false;
  }
  *t = approach == 0.0f ? 0.0f : height / approach;
  return true;
}
DETIP_NATIVE(sub_82244418, mlRayHitPlane);

// stage 1 not verified yet
// mlVecInBox(point, min, max): whether point lies inside the box min..max, edges included. A NaN fails no test, so it
// is inside. Proposed name.
bool mlVecInBox(const mlVec* point, const mlVec* min, const mlVec* max) {
  if (point->x < min->x || point->y < min->y || point->z < min->z) {
    return false;
  }
  return !(point->x > max->x || point->y > max->y || point->z > max->z);
}
DETIP_NATIVE(sub_822444A0, mlVecInBox);

// mlSphereInFrustum(frustum, centre, radius, plane): whether the sphere is inside or touches every plane of the
// frustum. Testing starts at the plane *plane and goes round all six; the plane that rejects the sphere is stored back
// there so the next test starts with it. Proposed name.
bool mlSphereInFrustum(const mlFrustum_s* frustum, const mlVec* centre, float radius, uint8_t* plane) {
  uint32_t index = *plane;
  for (int tested = 0; tested < 6; ++tested) {
    const mlVec4& bound = frustum->planes[index];
    const float distance = bound.x * centre->x + bound.y * centre->y + bound.z * centre->z - bound.w;
    if (distance > radius) {
      *plane = static_cast<uint8_t>(index);
      return false;
    }
    ++index;
    if (index > 5) {
      index = 0;
    }
  }
  return true;
}
DETIP_NATIVE(sub_82244500, mlSphereInFrustum);

// stage 1 not verified yet
// mlLine2DIntersect(a0, a1, b0, b1, out): where the line through a0 and a1 crosses the line through b0 and b1, by
// Cramer's rule. Returns false, writing nothing, for parallel lines. Proposed name.
bool mlLine2DIntersect(const mlVec2* a0, const mlVec2* a1, const mlVec2* b0, const mlVec2* b1, mlVec2* out) {
  const float a_dx = a0->x - a1->x;
  const float a_dy = a1->y - a0->y;
  const float b_dx = b0->x - b1->x;
  const float b_dy = b1->y - b0->y;
  const float a_cross = a1->x * a0->y - a0->x * a1->y;
  const float b_cross = b1->x * b0->y - b0->x * b1->y;
  const float det = b_dx * a_dy - b_dy * a_dx;
  if (det == 0.0f) {
    return false;
  }
  const float inverse_det = 1.0f / det;
  const float x = b_cross * a_dx - b_dx * a_cross;
  const float y = b_dy * a_cross - b_cross * a_dy;
  *out = {x * inverse_det, y * inverse_det};
  return true;
}
DETIP_NATIVE(sub_822446E8, mlLine2DIntersect);

// mlRayHitTriangle(a, b, c, origin, dir, t): whether the segment from origin to origin + dir meets the front of the
// triangle a, b, c (Moller and Trumbore, culling a determinant under 2e-7), with t the distance along dir (stored once
// the barycentric tests pass, even when t then fails). Proposed name.
bool mlRayHitTriangle(const mlVec* a, const mlVec* b, const mlVec* c, const mlVec* origin, const mlVec* dir, float* t) {
  const mlVec e1 = *b - *a;
  const mlVec e2 = *c - *a;
  const mlVec p = Cross(*dir, e2);
  const float det = Dot(p, e1);
  if (det < kDetEpsilon) {
    return false;
  }
  const mlVec s = *origin - *a;
  const float u = Dot(s, p);
  if (u < 0.0f || u > det) {
    return false;
  }
  const mlVec q = Cross(s, e1);
  const float v = Dot(*dir, q);
  if (v < 0.0f || v + u > det) {
    return false;
  }
  const float hit = Dot(q, e2) / det;
  *t = hit;
  if (hit < 0.0f) {
    return false;
  }
  return !(hit > 1.0f);
}
DETIP_NATIVE(sub_822451A8, mlRayHitTriangle);

// mlRayHitTriangleUV(a, b, c, origin, dir, t, u, v): mlRayHitTriangle, scaling by 1 / det instead of dividing, and on a
// hit also the barycentric u and v of the point.
// Proposed name.
bool mlRayHitTriangleUV(const mlVec* a, const mlVec* b, const mlVec* c, const mlVec* origin, const mlVec* dir, float* t, float* u_out, float* v_out) {
  const mlVec e1 = *b - *a;
  const mlVec e2 = *c - *a;
  const mlVec p = Cross(*dir, e2);
  const float det = Dot(p, e1);
  if (det < kDetEpsilon) {
    return false;
  }
  const mlVec s = *origin - *a;
  const float u = Dot(s, p);
  if (u < 0.0f || u > det) {
    return false;
  }
  const mlVec q = Cross(s, e1);
  const float v = Dot(*dir, q);
  if (v < 0.0f || v + u > det) {
    return false;
  }
  const float inverse_det = 1.0f / det;
  const float hit = Dot(q, e2) * inverse_det;
  *t = hit;
  if (hit < 0.0f || hit > 1.0f) {
    return false;
  }
  *u_out = inverse_det * u;
  *v_out = inverse_det * v;
  return true;
}
DETIP_NATIVE(sub_82245300, mlRayHitTriangleUV);

// mlSlabProject(a, b, offset, c, d, bias, half_width, scale, a_distance, c_distance, inside): one axis of a slab test
// along the direction b. inside is cleared, then set when |d . b| < half_width; c_distance is
// (c . b) * scale - bias - offset and a_distance (a . c) * scale - bias - offset.
// A helper of mlIntersectMovingCircleWithBox. Proposed name.
void mlSlabProject(const mlVec* a, const mlVec* b, float offset, const mlVec* c, const mlVec* d, float bias, float half_width, float scale, float* a_distance, float* c_distance, uint32_t* inside) {
  const float along = Dot(*d, *b);
  *inside = -along - half_width < 0.0f && along - half_width < 0.0f ? 1 : 0;
  *c_distance = Dot(*c, *b) * scale - bias - offset;
  *a_distance = Dot(*a, *c) * scale - bias - offset;
}
DETIP_NATIVE(sub_82245AE8, mlSlabProject);

}  // namespace detip::native::ml

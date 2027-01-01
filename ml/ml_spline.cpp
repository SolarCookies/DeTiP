// ml_spline, native: splines through float keys and points.

#include "ml/ml_spline.h"

#include "ml/ml_spline_segment.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

// One component of the quadratic Bezier: a * u^2 + 2 * b * u * t + c * t^2, with u = 1 - t.
float QuadraticBezier(float a, float b, float c, float t, float u) {
  const float middle = b * u * t * 2.0f + a * u * u;
  return middle + c * t * t;
}

}  // namespace

// mlSplineCatmullRom(count, t, keys, looped): the Catmull Rom spline through count float keys at t (0..1), looped or
// open as mlSplineGetSegment finds the segment.
float mlSplineCatmullRom(uint32_t count, float t, const float* keys, int32_t looped) {
  uint16_t prev = 0, segment = 0, next = 0, after = 0;
  const float s = mlSplineGetSegment(count, t, &prev, &segment, &next, &after, looped);
  const float p0 = keys[prev];
  const float p1 = keys[segment];
  const float p2 = keys[next];
  const float p3 = keys[after];
  const float d21 = p2 - p1;
  const float d30 = p3 - p0;
  const float s13 = p1 + p3;
  const float d20 = p2 - p0;
  const float c2_part = d21 * 2.0f + p0;
  const float c3_part = d30 - d21;
  const float c3 = c3_part * 0.5f - d21;
  return p1 + (d20 * 0.5f + (c2_part - s13 * 0.5f + c3 * s) * s) * s;
}
DETIP_NATIVE(sub_8224AA18, mlSplineCatmullRom);

// stage 1 not verified yet
// mlVecQuadraticBezier(out, t, a, b, c): the quadratic Bezier from a to c with control point b, at t. Every input is
// read before out is written, so out may be any of them.
void mlVecQuadraticBezier(mlVec* out, float t, const mlVec* a, const mlVec* b, const mlVec* c) {
  const float u = 1.0f - t;
  const float ax = a->x, ay = a->y, az = a->z;
  const float bx = b->x, by = b->y, bz = b->z;
  const float cx = c->x, cy = c->y, cz = c->z;
  const float x = QuadraticBezier(ax, bx, cx, t, u);
  const float y = QuadraticBezier(ay, by, cy, t, u);
  const float z = QuadraticBezier(az, bz, cz, t, u);
  *out = {x, y, z};
}
DETIP_NATIVE(sub_8224BE20, mlVecQuadraticBezier);

}  // namespace detip::native::ml

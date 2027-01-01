// support_frustum, native: view frustums as six planes (from +0x48, a, b, c and d each): moved by a matrix, their d
// negated, the sphere test against the first four, and the planes made from a view projection matrix.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "ml/ml_isect.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr uint32_t kPlaneCount = 6;
constexpr uint32_t kSidePlaneCount = 4;  // the planes the sphere test uses

// A plane's four components worked out, then scaled to a unit normal: by 1 over the length of (a, b, c).
template <typename Component>
void BuildPlane(ml::mlFrustum_s* frustum, uint32_t index, Component component) {
  const float a = component(0);
  const float b = component(1);
  const float c = component(2);
  const float d = component(3);
  const float scale = 1.0f / ml::Length({a, b, c});
  frustum->planes[index] = {a * scale, b * scale, c * scale, d * scale};
}

}  // namespace

// supportFrustumTransformFrustum(dst, src, mtx): each plane of src transformed by mtx into dst, through a copy (the
// original's frame holds the plane in and out).
void supportFrustumTransformFrustum(ml::mlFrustum_s* dst, const ml::mlFrustum_s* src, const ml::mlMtx44* mtx) {
  for (uint32_t index = 0; index < kPlaneCount; ++index) {
    const ml::mlVec4 in = src->planes[index];
    ml::mlVec4 out{};
    d3dx::D3DXVec4Transform(&out, &in, mtx);
    dst->planes[index] = out;
  }
}
DETIP_NATIVE(sub_8228B960, supportFrustumTransformFrustum);

// supportFrustumNegateD(frustum): the d of every plane negated (all six read before any is written).
void supportFrustumNegateD(ml::mlFrustum_s* frustum) {
  float d[kPlaneCount];
  for (uint32_t i = 0; i < kPlaneCount; ++i) {
    d[i] = -frustum->planes[i].w;
  }
  for (uint32_t i = 0; i < kPlaneCount; ++i) {
    frustum->planes[i].w = d[i];
  }
}
DETIP_NATIVE(sub_8228B9E8, supportFrustumNegateD);

// supportFrustumIsSpherePartiallyEnclosed(frustum, center, radius): 0 when the sphere lies beyond any of the first four
// planes by more than its radius (a * x + b * y + c * z + d above radius), else 1.
int32_t supportFrustumIsSpherePartiallyEnclosed(const ml::mlFrustum_s* frustum, const ml::mlVec* center, float radius) {
  for (uint32_t i = 0; i < kSidePlaneCount; ++i) {
    const ml::mlVec4& plane = frustum->planes[i];
    const float distance = plane.x * center->x + plane.y * center->y + plane.z * center->z + plane.w;
    if (distance > radius) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8228BA38, supportFrustumIsSpherePartiallyEnclosed);

// supportFrustumConstructFrustum(matrix, frustum): the six planes of the view frustum of a view projection matrix, each
// the negated sum or difference of its columns, normalized, in the original's order: plane 0 from column 0 plus 3, 1
// from 3 less 0, 3 from 1 plus 3, 2 from 3 less 1, 5 from column 2 and 4 from 3 less 2 (in D3D's terms the left,
// right, bottom, top, near and far planes).
void supportFrustumConstructFrustum(const ml::mlMtx44* matrix, ml::mlFrustum_s* frustum) {
  const float (&m)[4][4] = matrix->m;
  BuildPlane(frustum, 0, [&](uint32_t row) { return -(m[row][0] + m[row][3]); });
  BuildPlane(frustum, 1, [&](uint32_t row) { return -(m[row][3] - m[row][0]); });
  BuildPlane(frustum, 3, [&](uint32_t row) { return -(m[row][1] + m[row][3]); });
  BuildPlane(frustum, 2, [&](uint32_t row) { return -(m[row][3] - m[row][1]); });
  BuildPlane(frustum, 5, [&](uint32_t row) { return -m[row][2]; });
  BuildPlane(frustum, 4, [&](uint32_t row) { return -(m[row][3] - m[row][2]); });
}
DETIP_NATIVE(sub_8228BA98, supportFrustumConstructFrustum);

}  // namespace detip::native::support

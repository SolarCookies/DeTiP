// support_frustum_ida, native: a camera's clipping frustum in the world: six points (the far plane's four corners, the
// eye and the point on the near plane ahead) and six planes (left, right, top, bottom, far and near), built in camera
// space, normalised, turned into the world by the camera's matrix and given their distances. Retail 0x8228BE08, never
// decompiled in stage 1 game/support/support_frustum.cpp, so converted straight from the IDB.

#include "game/support/support_frustum_ida.h"

#include <bit>
#include <cstring>

#include "core/native.h"
#include "math/math_trig.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr float kFovToHalfRadians = std::bit_cast<float>(0x3C0EFA35u);  // 0x82161298: pi / 360

constexpr int kPoints = 6;
constexpr int kPlanes = 6;

// A plane's distance: its normal against a point it holds.
float PlaneDistance(const ml::mlVec4& plane, const ml::mlVec& point) {
  return point.x * plane.x + plane.y * point.y + plane.z * point.z;
}

}  // namespace

// supportFrustumConstructClippingFrustum(fovY, aspect, nearDist, farDist, camToWorld, out): fovY in degrees. The
// half height of the far plane is tan(fovY / 2) times the far distance, its half width that times the aspect. The
// planes' normals face out of the frustum (the near plane's along +z, the far plane's along -z); the side planes pass
// through the eye, the far plane through the first corner and the near plane through the point ahead.
void supportFrustumConstructClippingFrustum(float fovY, float aspect, float nearDist, float farDist, const ml::mlMtx44* camToWorld, ml::mlFrustum_s* out) {
  const float half = fovY * kFovToHalfRadians;
  const float sine = math::mathSin(static_cast<double>(half));
  const float cosine = math::mathCos(static_cast<double>(half));
  const float tangent = sine / cosine;
  const float height = tangent * farDist;
  const float width = tangent * aspect * farDist;
  const ml::mlVec points[kPoints] = {
      {-width, height, -farDist},
      {width, height, -farDist},
      {-width, -height, -farDist},
      {width, -height, -farDist},
      {0.0f, 0.0f, 0.0f},
      {0.0f, 0.0f, -nearDist},
  };
  ml::mlVec normals[kPlanes] = {
      {-farDist, 0.0f, width},
      {farDist, 0.0f, width},
      {0.0f, farDist, height},
      {0.0f, -farDist, height},
      {0.0f, 0.0f, -farDist},
      {0.0f, 0.0f, nearDist},
  };
  for (ml::mlVec& normal : normals) {
    normal *= ml::mlFastInvSqrt(LengthSq(normal));
  }
  for (int plane = 0; plane < kPlanes; ++plane) {
    const ml::mlVec turned = TransformVector(normals[plane], *camToWorld);
    out->planes[plane].x = turned.x;
    out->planes[plane].y = turned.y;
    out->planes[plane].z = turned.z;
  }
  ml::mlVec world[kPoints];
  ml::mlVec3TransformCoord6(camToWorld, points, world);
  std::memcpy(out->unknown00, world, sizeof(world));
  const ml::mlVec& eye = world[4];
  for (int plane = 0; plane < 4; ++plane) {
    out->planes[plane].w = PlaneDistance(out->planes[plane], eye);
  }
  out->planes[4].w = PlaneDistance(out->planes[4], world[0]);
  out->planes[5].w = PlaneDistance(out->planes[5], world[5]);
}
DETIP_NATIVE(sub_8228BE08, supportFrustumConstructClippingFrustum);

}  // namespace detip::native::support

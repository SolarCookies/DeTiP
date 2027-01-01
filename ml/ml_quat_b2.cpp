// ml_quat_b2, native: quaternions from and to pitch, yaw and roll and rotation matrices, and vectors rotated by them.

#include "ml/ml_quat_b2.h"

#include <bit>
#include <cmath>

#include "math/math_trig.h"
#include "ml/ml_rsqrt.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

constexpr float kNearZero = std::bit_cast<float>(0x358637BDu);  // 0x82161240: 1e-6

}  // namespace

// mlQuatFromRotPYR(out, rotation) (name proposed, the beta's): the quaternion of pitch, yaw and roll, the rotation
// mlMtxRotationPYR builds. All of rotation is read before out is written.
void mlQuatFromRotPYR(mlQuat* out, const mlRot_s* rotation) {
  const float half_pitch = rotation->p * 0.5f;
  const float sp = math::mathSin(half_pitch);
  const float cp = math::mathCos(half_pitch);
  const float half_yaw = rotation->y * 0.5f;
  const float sy = math::mathSin(half_yaw);
  const float cy = math::mathCos(half_yaw);
  const float half_roll = rotation->r * 0.5f;
  const float sr = math::mathSin(half_roll);
  const float cr = math::mathCos(half_roll);

  const float cy_cp = cy * cp;
  const float cy_sp = cy * sp;
  const float sy_sp = sy * sp;
  const float sy_cp = sy * cp;
  out->x = sy_cp * sr + cy_sp * cr;
  out->y = sy_cp * cr - cy_sp * sr;
  out->z = cy_cp * sr - sy_sp * cr;
  out->w = sy_sp * sr + cy_cp * cr;
}
DETIP_NATIVE(sub_82249480, mlQuatFromRotPYR);

// mlQuatMultVec(q, v, out): v rotated by q, q * v * conjugate(q) worked out in full. out may be v.
void mlQuatMultVec(const mlQuat* q, const mlVec* v, mlVec* out) {
  // q * v, v as a quaternion with w 0 (tw is minus its w).
  const float tx = q->w * v->x + q->y * v->z - q->z * v->y;
  const float ty = q->w * v->y + q->z * v->x - q->x * v->z;
  const float tz = q->w * v->z + q->x * v->y - q->y * v->x;
  const float tw = q->x * v->x + q->y * v->y + q->z * v->z;

  // Times conjugate(q).
  out->x = tw * q->x + tx * q->w + tz * q->y - ty * q->z;
  out->y = tw * q->y + ty * q->w + tx * q->z - tz * q->x;
  out->z = tw * q->z + tz * q->w + ty * q->x - tx * q->y;
}
DETIP_NATIVE(sub_82249568, mlQuatMultVec);

// mlQuatFromMtx(out, m) (name proposed): the quaternion of the rotation matrix m. With a positive trace w comes from the
// trace; otherwise from the largest diagonal element (the first of equals), and a zero there gives a zero scale.
void mlQuatFromMtx(mlQuat* out, const mlMtx44* m) {
  const float m00 = m->m[0][0];
  const float m11 = m->m[1][1];
  const float m22 = m->m[2][2];
  const float trace = m00 + m11 + m22;
  if (trace > 0.0f) {
    const float s = trace + 1.0f;
    const float scale = mlFastInvSqrt(s) * 0.5f;
    *out = {(m->m[1][2] - m->m[2][1]) * scale, (m->m[2][0] - m->m[0][2]) * scale, (m->m[0][1] - m->m[1][0]) * scale, scale * s};
    return;
  }

  constexpr int kNext[3] = {1, 2, 0};
  int i = 0;
  if (m11 > m00) {
    i = 1;
  }
  if (m22 > m->m[i][i]) {
    i = 2;
  }
  const int j = kNext[i];
  const int k = kNext[j];
  float* const axes[3] = {&out->x, &out->y, &out->z};

  const float s = m->m[i][i] - m->m[j][j] - m->m[k][k] + 1.0f;
  float scale = 0.0f;
  if (s != 0.0f) {
    scale = mlFastInvSqrt(s) * 0.5f;
  }
  *axes[i] = scale * s;
  *axes[j] = (m->m[j][i] + m->m[i][j]) * scale;
  *axes[k] = (m->m[k][i] + m->m[i][k]) * scale;
  out->w = (m->m[j][k] - m->m[k][j]) * scale;
}
DETIP_NATIVE(sub_82249618, mlQuatFromMtx);

// mlQuatGetRotPYR(q, out) (name proposed): the pitch, yaw and roll of q, the inverse of mlQuatFromRotPYR. Pitched
// within 1e-6 of straight up or down (or a NaN), yaw is 0 and roll takes the whole turn about the vertical.
void mlQuatGetRotPYR(const mlQuat* q, mlRot_s* out) {
  const float x = q->x, y = q->y, z = q->z, w = q->w;
  const float x2 = x * 2.0f;
  const float y2 = y * 2.0f;
  const float z2 = z * 2.0f;
  const float xz2 = x * z2;
  const float yy2 = y * y2;
  const float xx2 = x * x2;
  const float wx2 = w * x2;
  const float zz2 = z * z2;
  const float wz2 = w * z2;
  const float xy2 = x * y2;

  // Row 2 of the matrix: forward is (sin yaw cos pitch, minus sin pitch, cos yaw cos pitch).
  const float forward_x = xz2 + w * y2;
  const float forward_y = y * z2 - wx2;
  const float forward_z = 1.0f - (yy2 + xx2);
  const float cos_pitch = std::sqrt(forward_x * forward_x + forward_z * forward_z);
  if (cos_pitch > kNearZero) {
    const float zz_xx = zz2 + xx2;
    *out = {math::mathATan2(-forward_y, cos_pitch), math::mathATan2(forward_x, forward_z), math::mathATan2(xy2 + wz2, 1.0f - zz_xx)};
  } else {
    const float zz_yy = zz2 + yy2;
    const float xy_wz = xy2 - wz2;
    *out = {math::mathATan2(-forward_y, cos_pitch), 0.0f, math::mathATan2(-xy_wz, 1.0f - zz_yy)};
  }
}
DETIP_NATIVE(sub_82249828, mlQuatGetRotPYR);

}  // namespace detip::native::ml

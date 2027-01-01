// ml_mtx, native: 4x4 matrices. Row vectors, v' = v * M, the translation in row 3.

#include "ml/ml_mtx.h"

#include "lib/maths/mtx44.h"
#include "math/math_quat.h"
#include "math/math_scalar.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

namespace {

// Rows 0 to 2 get a zero in column 3, row 3 a one.
void ClearColumn3(mlMtx44* out) {
  out->m[0][3] = 0.0f;
  out->m[1][3] = 0.0f;
  out->m[2][3] = 0.0f;
  out->m[3][3] = 1.0f;
}

struct SinCos {
  float sin, cos;
};

SinCos SinCosOf(float angle) {
  SinCos result;
  math::mathSinCos(angle, &result.sin, &result.cos);
  return result;
}

}  // namespace

// mlMtxMultVec(m, v, out) (name proposed): the point v transformed by m, v * M with the translation and no divide.
// Every input is read before out is written, so out may be v.
void mlMtxMultVec(const mlMtx44* m, const mlVec* v, mlVec* out) {
  *out = TransformPoint(*v, *m);
}
DETIP_NATIVE(sub_82929A90, mlMtxMultVec);

// stage 1 not verified yet
// mlMtxMultVecProject(m, v, out) (name proposed): the point v transformed by m and divided by the w it gets, as
// D3DXVec3TransformCoord. Every input is read before out is written, so out may be v.
void mlMtxMultVecProject(const mlMtx44* m, const mlVec* v, mlVec* out) {
  const float out_w = m->m[0][3] * v->x + m->m[1][3] * v->y + m->m[2][3] * v->z + m->m[3][3];
  *out = TransformPoint(*v, *m) * (1.0f / out_w);
}
DETIP_NATIVE(sub_82929B10, mlMtxMultVecProject);

// mlMtxTrans(m, x, y, z): the translation by (x, y, z), the identity otherwise.
void mlMtxTrans(mlMtx44* m, float x, float y, float z) {
  for (int row = 0; row < 3; ++row) {
    for (int column = 0; column < 4; ++column) {
      m->m[row][column] = row == column ? 1.0f : 0.0f;
    }
  }
  m->m[3][0] = x;
  m->m[3][1] = y;
  m->m[3][2] = z;
  m->m[3][3] = 1.0f;
}
DETIP_NATIVE(sub_82929BD0, mlMtxTrans);

// mlMtxOrthoOffCenter(out, top, bottom, left, right, z_near, z_far): a right handed orthographic projection of the box,
// depth to 0..1, as D3DXMatrixOrthoOffCenterRH (the arguments come in this order).
void mlMtxOrthoOffCenter(mlMtx44* out, float top, float bottom, float left, float right, float z_near, float z_far) {
  const float inverse_width = 1.0f / (right - left);
  out->m[0][0] = inverse_width * 2.0f;
  out->m[0][1] = 0.0f;
  out->m[0][2] = 0.0f;
  out->m[1][0] = 0.0f;
  const float inverse_height = 1.0f / (top - bottom);
  out->m[1][1] = inverse_height * 2.0f;
  out->m[1][2] = 0.0f;
  out->m[2][0] = 0.0f;
  out->m[2][1] = 0.0f;
  const float inverse_depth = 1.0f / (z_far - z_near);
  out->m[2][2] = -inverse_depth;
  out->m[3][0] = -((left + right) * inverse_width);
  out->m[3][1] = -((top + bottom) * inverse_height);
  out->m[3][2] = -(inverse_depth * z_near);
  ClearColumn3(out);
}
DETIP_NATIVE(sub_82929C28, mlMtxOrthoOffCenter);

// mlMtxScaleEulerTranslate(out, sx, sy, sz, pitch, yaw, roll, tx, ty, tz): scale, then the rotation about the fixed x,
// y and z axes in that order, then the translation. A scale of exactly 1 leaves its row as it is (a NaN scale is
// applied).
void mlMtxScaleEulerTranslate(mlMtx44* out, float sx, float sy, float sz, float pitch, float yaw, float roll, float tx, float ty, float tz) {
  const SinCos p = SinCosOf(pitch);
  const SinCos y = SinCosOf(yaw);
  const SinCos r = SinCosOf(roll);
  const float cr_sy = r.cos * y.sin, sr_sy = r.sin * y.sin;
  const float row0[3] = {r.cos * y.cos, r.sin * y.cos, -y.sin};
  const float row1[3] = {cr_sy * p.sin - r.sin * p.cos, sr_sy * p.sin + r.cos * p.cos, y.cos * p.sin};
  const float row2[3] = {cr_sy * p.cos + r.sin * p.sin, sr_sy * p.cos - r.cos * p.sin, y.cos * p.cos};
  const float scales[3] = {sx, sy, sz};
  const float* const rows[3] = {row0, row1, row2};
  for (int row = 0; row < 3; ++row) {
    for (int column = 0; column < 3; ++column) {
      out->m[row][column] = scales[row] == 1.0f ? rows[row][column] : rows[row][column] * scales[row];
    }
  }
  out->m[3][0] = tx;
  out->m[3][1] = ty;
  out->m[3][2] = tz;
  ClearColumn3(out);
}
DETIP_NATIVE(sub_82929CC8, mlMtxScaleEulerTranslate);

// Stage 1 not verified yet.
// mlMtxScaleQuatTranslate(out, sx, sy, sz, qx, qy, qz, qw, tx, ty, tz) (name proposed): scale, then the rotation of the
// quaternion, then the translation. A w of exactly 1 is taken as no rotation at all, whatever x, y and z are. A scale
// of exactly 1 leaves its row as it is (a NaN scale is applied).
void mlMtxScaleQuatTranslate(mlMtx44* out, float sx, float sy, float sz, float qx, float qy, float qz, float qw, float tx, float ty, float tz) {
  if (qw == 1.0f) {
    for (int row = 0; row < 4; ++row) {
      for (int column = 0; column < 4; ++column) {
        out->m[row][column] = row == column ? 1.0f : 0.0f;
      }
    }
  } else {
    mlQuat rotation;
    math::mathQuatSet(&rotation, qx, qy, qz, qw);
    maths::mtx44Quat(out, &rotation);
  }
  out->m[3][0] = tx;
  out->m[3][1] = ty;
  out->m[3][2] = tz;
  const float scales[3] = {sx, sy, sz};
  for (int row = 0; row < 3; ++row) {
    if (scales[row] == 1.0f) {
      continue;
    }
    for (int column = 0; column < 3; ++column) {
      out->m[row][column] *= scales[row];
    }
  }
  ClearColumn3(out);
}
DETIP_NATIVE(sub_82929FC8, mlMtxScaleQuatTranslate);

}  // namespace detip::native::ml

// ml_mtx_b2, native: rotation matrices from angles and back, and points through a matrix.
//
// Row vectors, as everywhere in ml: a point p becomes p * M, the translation in row 3.

#include "ml/ml_mtx_b2.h"

#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

void SetRows(mlMtx44* out, const float (&rows)[4][4]) {
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      out->m[row][column] = rows[row][column];
    }
  }
}

}  // namespace

// mlMtxRotationPYR(out, rotation) (name proposed): the rotation matrix of pitch, yaw and roll, roll applied first, then
// pitch, then yaw (row 2 is the forward axis: sin yaw cos pitch, minus sin pitch, cos yaw cos pitch). No translation.
void mlMtxRotationPYR(mlMtx44* out, const mlRot_s* rotation) {
  const float pitch = rotation->p;
  const float sp = math::mathSin(pitch);
  const float cp = math::mathCos(pitch);
  const float yaw = rotation->y;
  const float sy = math::mathSin(yaw);
  const float cy = math::mathCos(yaw);
  const float roll = rotation->r;
  const float sr = math::mathSin(roll);
  const float cr = math::mathCos(roll);

  const float cr_cy = cr * cy;
  const float sy_sp = sy * sp;
  const float sr_cy = sr * cy;
  const float cr_sy = cr * sy;
  const float cr_cy_sp = cr_cy * sp;
  SetRows(out, {
                   {cr_cy + sy_sp * sr, sr * cp, sr_cy * sp - cr_sy, 0.0f},
                   {sy_sp * cr - sr_cy, cr * cp, cr_cy_sp + sr * sy, 0.0f},
                   {sy * cp, -sp, cy * cp, 0.0f},
                   {0.0f, 0.0f, 0.0f, 1.0f},
               });
}
DETIP_NATIVE(sub_82246F38, mlMtxRotationPYR);

// mlMtxGetYPR(m, out): the pitch, yaw and roll of a rotation matrix, the inverse of mlMtxRotationPYR. Pitch is asin of
// minus m[2][1], held at plus or minus pi/2 outside -1..1 (a NaN gives pi/2). Yaw is atan2(m[2][0], m[2][2]), or
// atan2(m[1][0], m[1][2]) when both are zero (pitched straight up or down), or 0 when those are too. Roll is
// atan2(m[0][1], m[1][1]), or 0 when both are zero.
void mlMtxGetYPR(const mlMtx44* m, mlRot_s* out) {
  const float sine = -m->m[2][1];
  float pitch;
  if (sine < 1.0f) {
    pitch = sine > -1.0f ? math::mlTrigASin(sine) : -ml::kHalfPi;
  } else {
    pitch = ml::kHalfPi;
  }
  out->p = pitch;

  if (m->m[2][0] != 0.0f || m->m[2][2] != 0.0f) {
    out->y = math::mathATan2(m->m[2][0], m->m[2][2]);
  } else if (m->m[1][0] != 0.0f || m->m[1][2] != 0.0f) {
    out->y = math::mathATan2(m->m[1][0], m->m[1][2]);
  } else {
    out->y = 0.0f;
  }

  if (m->m[0][1] != 0.0f || m->m[1][1] != 0.0f) {
    out->r = math::mathATan2(m->m[0][1], m->m[1][1]);
  } else {
    out->r = 0.0f;
  }
}
DETIP_NATIVE(sub_82247058, mlMtxGetYPR);

// mlMtxRotationAxisSinCos(out, axis, s, c): the rotation about the axis 'x', 'y' or 'z' (either case) whose angle has
// sine s and cosine c. Any other letter leaves out as it is.
void mlMtxRotationAxisSinCos(mlMtx44* out, uint32_t axis, float s, float c) {
  switch (axis & 0xFF) {
    case 'X':
    case 'x':
      SetRows(out, {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, c, s, 0.0f}, {0.0f, -s, c, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}});
      return;
    case 'Y':
    case 'y':
      SetRows(out, {{c, 0.0f, -s, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {s, 0.0f, c, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}});
      return;
    case 'Z':
    case 'z':
      SetRows(out, {{c, s, 0.0f, 0.0f}, {-s, c, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}});
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82247290, mlMtxRotationAxisSinCos);

// mlMtxRotationAxis(out, axis, angle): the rotation by angle radians about the axis 'x', 'y' or 'z'.
void mlMtxRotationAxis(mlMtx44* out, uint32_t axis, float angle) {
  const float s = math::mathSin(angle);
  const float c = math::mathCos(angle);
  mlMtxRotationAxisSinCos(out, axis, s, c);
}
DETIP_NATIVE(sub_82247220, mlMtxRotationAxis);

// mlVec3TransformCoord6(m, points, out) (name proposed): six points through m as mlVec3TransformCoord does, for the
// clipping frustum. out may be points.
void mlVec3TransformCoord6(const mlMtx44* m, const mlVec* points, mlVec* out) {
  for (int i = 0; i < 6; ++i) {
    out[i] = TransformPoint(points[i], *m);
  }
}
DETIP_NATIVE(sub_822474F0, mlVec3TransformCoord6);

// mlVec3TransformCoord(m, v, out): the point v through m, translation included, w taken as 1 and not divided by. out
// may be v.
void mlVec3TransformCoord(const mlMtx44* m, const mlVec* v, mlVec* out) {
  *out = TransformPoint(*v, *m);
}
DETIP_NATIVE(sub_822477D0, mlVec3TransformCoord);

// mlVec4Transform(m, v, out) (name proposed): the homogeneous vector v through m. out may be v.
void mlVec4Transform(const mlMtx44* m, const mlVec4* v, mlVec4* out) {
  const auto coordinate = [&](int column) { return v->x * m->m[0][column] + v->y * m->m[1][column] + v->z * m->m[2][column] + v->w * m->m[3][column]; };
  *out = {coordinate(0), coordinate(1), coordinate(2), coordinate(3)};
}
DETIP_NATIVE(sub_82247850, mlVec4Transform);

}  // namespace detip::native::ml

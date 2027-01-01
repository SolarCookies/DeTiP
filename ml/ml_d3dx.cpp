// ml_d3dx, native: the XDK's matrix and quaternion functions (ml_d3dx.h), library code on the console. The documented
// formulas in single precision; the console's vector versions round some sums differently in the last bit.

#include "ml/ml_d3dx.h"

#include <cmath>

#include "core/native.h"
#include "core/native_libm.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::d3dx {

namespace {

ml::mlMtx44 Identity() {
  return {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
}

// Zero for a vector of no length.
ml::mlVec Normalised(const ml::mlVec& v) {
  const float length = Length(v);
  return length == 0.0f ? ml::mlVec{0.0f, 0.0f, 0.0f} : v / length;
}

}  // namespace

ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b) {
  ml::mlMtx44 product;
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      product.m[r][c] = a->m[r][0] * b->m[0][c] + a->m[r][1] * b->m[1][c] + a->m[r][2] * b->m[2][c] + a->m[r][3] * b->m[3][c];
    }
  }
  *out = product;
  return out;
}
DETIP_NATIVE(sub_827113F0, D3DXMatrixMultiply);

ml::mlMtx44* D3DXMatrixTranspose(ml::mlMtx44* out, const ml::mlMtx44* m) {
  ml::mlMtx44 transposed;
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      transposed.m[r][c] = m->m[c][r];
    }
  }
  *out = transposed;
  return out;
}
DETIP_NATIVE(sub_82711570, D3DXMatrixTranspose);

ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m) {
  // The 2 by 2 minors of the first two rows (s) and the last two (c), and the adjugate from them.
  const auto& a = m->m;
  const float s0 = a[0][0] * a[1][1] - a[1][0] * a[0][1];
  const float s1 = a[0][0] * a[1][2] - a[1][0] * a[0][2];
  const float s2 = a[0][0] * a[1][3] - a[1][0] * a[0][3];
  const float s3 = a[0][1] * a[1][2] - a[1][1] * a[0][2];
  const float s4 = a[0][1] * a[1][3] - a[1][1] * a[0][3];
  const float s5 = a[0][2] * a[1][3] - a[1][2] * a[0][3];
  const float c5 = a[2][2] * a[3][3] - a[3][2] * a[2][3];
  const float c4 = a[2][1] * a[3][3] - a[3][1] * a[2][3];
  const float c3 = a[2][1] * a[3][2] - a[3][1] * a[2][2];
  const float c2 = a[2][0] * a[3][3] - a[3][0] * a[2][3];
  const float c1 = a[2][0] * a[3][2] - a[3][0] * a[2][2];
  const float c0 = a[2][0] * a[3][1] - a[3][0] * a[2][1];
  const float det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
  if (determinant != nullptr) {
    *determinant = det;
  }
  if (det == 0.0f) {
    return nullptr;
  }
  const float scale = 1.0f / det;
  const ml::mlMtx44 inverse = {{{(a[1][1] * c5 - a[1][2] * c4 + a[1][3] * c3) * scale, (-a[0][1] * c5 + a[0][2] * c4 - a[0][3] * c3) * scale, (a[3][1] * s5 - a[3][2] * s4 + a[3][3] * s3) * scale, (-a[2][1] * s5 + a[2][2] * s4 - a[2][3] * s3) * scale},
                                {(-a[1][0] * c5 + a[1][2] * c2 - a[1][3] * c1) * scale, (a[0][0] * c5 - a[0][2] * c2 + a[0][3] * c1) * scale, (-a[3][0] * s5 + a[3][2] * s2 - a[3][3] * s1) * scale, (a[2][0] * s5 - a[2][2] * s2 + a[2][3] * s1) * scale},
                                {(a[1][0] * c4 - a[1][1] * c2 + a[1][3] * c0) * scale, (-a[0][0] * c4 + a[0][1] * c2 - a[0][3] * c0) * scale, (a[3][0] * s4 - a[3][1] * s2 + a[3][3] * s0) * scale, (-a[2][0] * s4 + a[2][1] * s2 - a[2][3] * s0) * scale},
                                {(-a[1][0] * c3 + a[1][1] * c1 - a[1][2] * c0) * scale, (a[0][0] * c3 - a[0][1] * c1 + a[0][2] * c0) * scale, (-a[3][0] * s3 + a[3][1] * s1 - a[3][2] * s0) * scale, (a[2][0] * s3 - a[2][1] * s1 + a[2][2] * s0) * scale}}};
  *out = inverse;
  return out;
}
DETIP_NATIVE(sub_82711658, D3DXMatrixInverse);

ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float sx, float sy, float sz) {
  *out = Identity();
  out->m[0][0] = sx;
  out->m[1][1] = sy;
  out->m[2][2] = sz;
  return out;
}
DETIP_NATIVE(sub_827118F8, D3DXMatrixScaling);

ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z) {
  *out = Identity();
  out->m[3][0] = x;
  out->m[3][1] = y;
  out->m[3][2] = z;
  return out;
}
DETIP_NATIVE(sub_82711A10, D3DXMatrixTranslation);

ml::mlMtx44* D3DXMatrixRotationAxis(ml::mlMtx44* out, const ml::mlVec* axis, float angle) {
  const ml::mlVec n = Normalised(*axis);
  const float s = libm::Sin(angle), c = libm::Cos(angle);
  const float t = 1.0f - c;
  *out = {{{t * n.x * n.x + c, t * n.x * n.y + s * n.z, t * n.x * n.z - s * n.y, 0.0f},
           {t * n.x * n.y - s * n.z, t * n.y * n.y + c, t * n.y * n.z + s * n.x, 0.0f},
           {t * n.x * n.z + s * n.y, t * n.y * n.z - s * n.x, t * n.z * n.z + c, 0.0f},
           {0.0f, 0.0f, 0.0f, 1.0f}}};
  return out;
}
DETIP_NATIVE(sub_82711AE0, D3DXMatrixRotationAxis);

ml::mlMtx44* D3DXMatrixRotationQuaternion(ml::mlMtx44* out, const ml::mlQuat* q) {
  const float x = q->x, y = q->y, z = q->z, w = q->w;
  *out = {{{1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + z * w), 2.0f * (x * z - y * w), 0.0f},
           {2.0f * (x * y - z * w), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z + x * w), 0.0f},
           {2.0f * (x * z + y * w), 2.0f * (y * z - x * w), 1.0f - 2.0f * (x * x + y * y), 0.0f},
           {0.0f, 0.0f, 0.0f, 1.0f}}};
  return out;
}
DETIP_NATIVE(sub_82711DD0, D3DXMatrixRotationQuaternion);

ml::mlMtx44* D3DXMatrixLookAtLH(ml::mlMtx44* out, const ml::mlVec* eye, const ml::mlVec* at, const ml::mlVec* up) {
  const ml::mlVec z = Normalised(*at - *eye);
  const ml::mlVec x = Normalised(ml::Cross(*up, z));
  const ml::mlVec y = ml::Cross(z, x);
  const ml::mlVec from = *eye;
  *out = {{{x.x, y.x, z.x, 0.0f}, {x.y, y.y, z.y, 0.0f}, {x.z, y.z, z.z, 0.0f}, {-Dot(x, from), -Dot(y, from), -Dot(z, from), 1.0f}}};
  return out;
}
DETIP_NATIVE(sub_82711EF8, D3DXMatrixLookAtLH);

ml::mlMtx44* D3DXMatrixOrthoLH(ml::mlMtx44* out, float width, float height, float nearZ, float farZ) {
  *out = Identity();
  out->m[0][0] = 2.0f / width;
  out->m[1][1] = 2.0f / height;
  out->m[2][2] = 1.0f / (farZ - nearZ);
  out->m[3][2] = nearZ / (nearZ - farZ);
  return out;
}
DETIP_NATIVE(sub_82712420, D3DXMatrixOrthoLH);

ml::mlMtx44* D3DXMatrixPerspectiveFovLH(ml::mlMtx44* out, float fovY, float aspect, float nearZ, float farZ) {
  const float scale = 1.0f / libm::Tan(fovY * 0.5f);
  const float range = farZ / (farZ - nearZ);
  *out = {{{scale / aspect, 0.0f, 0.0f, 0.0f}, {0.0f, scale, 0.0f, 0.0f}, {0.0f, 0.0f, range, 1.0f}, {0.0f, 0.0f, -nearZ * range, 0.0f}}};
  return out;
}
DETIP_NATIVE(sub_82712088, D3DXMatrixPerspectiveFovLH);

// The XDK's order: the reciprocal widths first, each times twice the near plane.
ml::mlMtx44* D3DXMatrixPerspectiveOffCenterRH(ml::mlMtx44* out, float left, float right, float bottom, float top, float nearZ, float farZ) {
  const float twiceNear = nearZ * 2.0f;
  const float overWidth = 1.0f / (right - left);
  const float overHeight = 1.0f / (top - bottom);
  const float range = farZ / (nearZ - farZ);
  *out = {{{overWidth * twiceNear, 0.0f, 0.0f, 0.0f}, {0.0f, overHeight * twiceNear, 0.0f, 0.0f}, {(left + right) * overWidth, (bottom + top) * overHeight, range, -1.0f}, {0.0f, 0.0f, range * nearZ, 0.0f}}};
  return out;
}
DETIP_NATIVE(sub_827122E0, D3DXMatrixPerspectiveOffCenterRH);

ml::mlQuat* D3DXQuaternionRotationAxis(ml::mlQuat* out, const ml::mlVec* axis, float angle) {
  const ml::mlVec n = Normalised(*axis);
  const float s = libm::Sin(angle * 0.5f);
  out->x = s * n.x;
  out->y = s * n.y;
  out->z = s * n.z;
  out->w = libm::Cos(angle * 0.5f);
  return out;
}
DETIP_NATIVE(sub_82712520, D3DXQuaternionRotationAxis);

ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll) {
  const float sy = libm::Sin(yaw * 0.5f), cy = libm::Cos(yaw * 0.5f);
  const float sp = libm::Sin(pitch * 0.5f), cp = libm::Cos(pitch * 0.5f);
  const float sr = libm::Sin(roll * 0.5f), cr = libm::Cos(roll * 0.5f);
  *out = {cy * sp * cr + sy * cp * sr, sy * cp * cr - cy * sp * sr, cy * cp * sr - sy * sp * cr, cy * cp * cr + sy * sp * sr};
  return out;
}
DETIP_NATIVE(sub_82712728, D3DXQuaternionRotationYawPitchRoll);

void D3DXQuaternionToAxisAngle(const ml::mlQuat* quaternion, ml::mlVec* axis, float* angle) {
  if (axis != nullptr) {
    *axis = {quaternion->x, quaternion->y, quaternion->z};
  }
  if (angle != nullptr) {
    *angle = 2.0f * libm::ACos(quaternion->w);
  }
}

ml::mlVec4* D3DXVec4Transform(ml::mlVec4* out, const ml::mlVec4* v, const ml::mlMtx44* m) {
  const ml::mlVec4 in = *v;
  out->x = in.x * m->m[0][0] + in.y * m->m[1][0] + in.z * m->m[2][0] + in.w * m->m[3][0];
  out->y = in.x * m->m[0][1] + in.y * m->m[1][1] + in.z * m->m[2][1] + in.w * m->m[3][1];
  out->z = in.x * m->m[0][2] + in.y * m->m[1][2] + in.z * m->m[2][2] + in.w * m->m[3][2];
  out->w = in.x * m->m[0][3] + in.y * m->m[1][3] + in.z * m->m[2][3] + in.w * m->m[3][3];
  return out;
}
DETIP_NATIVE(sub_82711340, D3DXVec4Transform);

}  // namespace detip::native::d3dx

namespace detip::native::render {

ml::mlMtx44* render_D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b) {
  return d3dx::D3DXMatrixMultiply(out, a, b);
}

}  // namespace detip::native::render

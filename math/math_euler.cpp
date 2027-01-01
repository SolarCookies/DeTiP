// math_euler, native: Euler angles, after Ken Shoemake's generic routines (Graphics Gems IV). An order packs the first
// axis, the parity, whether the first axis repeats and whether the frame rotates; the axis table turns it into the axes
// i, j, k. The matrices here are the game's row vector ones, the transpose of Shoemake's.

#include "math/math_euler.h"

#include <bit>

#include "math/math_angle.h"
#include "math/math_scalar.h"
#include "math/math_scalar_b4.h"
#include "math/math_trig.h"
#include "core/native.h"

namespace detip::native::math {

namespace {

constexpr float kZero = 0.0f;                                     // 0x82000AC0
constexpr float kOne = 1.0f;                                      // 0x82000AB0
constexpr float kHalf = 0.5f;                                     // 0x82000AB8
constexpr float kTwo = 2.0f;                                      // 0x82000AB4
constexpr float kGimbalLock = std::bit_cast<float>(0x3727C5ACu);  // 0x82048190: 1e-5, a sine or cosine of the middle angle not above it is gimbal lock

// The order bits above the first axis.
constexpr uint32_t kOddParity = 0x4;
constexpr uint32_t kRepeatedAxis = 0x8;
constexpr uint32_t kRotatingFrame = 0x10;

struct Axes {
  uint8_t i, j, k, pad;
};

// byte_82B94AB0: the axes i, j, k of each order, 0 to 31. Only the first axis and the parity pick them, so the first
// eight repeat; first axis 3 has no axes and gives 0, 0, 0. The guest reads past the table for an order above 31.
constexpr Axes kAxisTable[32] = {
    {0, 1, 2, 0}, {1, 2, 0, 0}, {2, 0, 1, 0}, {0, 0, 0, 0}, {0, 2, 1, 0}, {1, 0, 2, 0}, {2, 1, 0, 0}, {0, 0, 0, 0},
    {0, 1, 2, 0}, {1, 2, 0, 0}, {2, 0, 1, 0}, {0, 0, 0, 0}, {0, 2, 1, 0}, {1, 0, 2, 0}, {2, 1, 0, 0}, {0, 0, 0, 0},
    {0, 1, 2, 0}, {1, 2, 0, 0}, {2, 0, 1, 0}, {0, 0, 0, 0}, {0, 2, 1, 0}, {1, 0, 2, 0}, {2, 1, 0, 0}, {0, 0, 0, 0},
    {0, 1, 2, 0}, {1, 2, 0, 0}, {2, 0, 1, 0}, {0, 0, 0, 0}, {0, 2, 1, 0}, {1, 0, 2, 0}, {2, 1, 0, 0}, {0, 0, 0, 0},
};

struct SinCos {
  float sin, cos;
};

SinCos SinCosOf(float angle) {
  SinCos result;
  mathSinCos(angle, &result.sin, &result.cos);
  return result;
}

}  // namespace

// mathQuatToMtx(q, out) (name proposed): the rotation matrix of the unit quaternion q, with no translation. Every
// component of q is read before out is written, so out may be q.
void mathQuatToMtx(const mlQuat* q, mlMtx44* out) {
  const float x = q->x, y = q->y, z = q->z, w = q->w;
  const float x2 = x * kTwo, y2 = y * kTwo, z2 = z * kTwo;
  const float xx = x * x2, yy = y * y2, zz = z * z2;
  const float xy = x * y2, xz = x * z2, yz = y * z2;
  const float wx = w * x2, wy = w * y2, wz = w * z2;
  out->m[0][0] = kOne - (zz + yy);
  out->m[0][1] = xy + wz;
  out->m[0][2] = xz - wy;
  out->m[0][3] = kZero;
  out->m[1][0] = xy - wz;
  out->m[1][1] = kOne - (zz + xx);
  out->m[1][2] = yz + wx;
  out->m[1][3] = kZero;
  out->m[2][0] = xz + wy;
  out->m[2][1] = yz - wx;
  out->m[2][2] = kOne - (yy + xx);
  out->m[2][3] = kZero;
  out->m[3][0] = kZero;
  out->m[3][1] = kZero;
  out->m[3][2] = kZero;
  out->m[3][3] = kOne;
}
DETIP_NATIVE(sub_82929588, mathQuatToMtx);

// mathMtxToEuler(m, order, x, y, z) (name proposed): the Euler angles of the rotation in m for the order (Shoemake's
// Eul_FromHMatrix). Close to gimbal lock (the middle angle's sine or cosine under 1e-5) the last angle is 0. Odd
// parity negates all three, a rotating frame swaps x and z. The matrix is read as each angle needs it.
void mathMtxToEuler(const mlMtx44* m, uint32_t order, float* x, float* y, float* z) {
  const Axes axes = kAxisTable[order];
  const uint32_t i = axes.i, j = axes.j, k = axes.k;
  if (order & kRepeatedAxis) {
    const float sin_y = mathSqrt(m->m[j][i] * m->m[j][i] + m->m[k][i] * m->m[k][i]);
    if (sin_y > kGimbalLock) {
      *x = mathATan2(m->m[j][i], m->m[k][i]);
      *y = mathATan2(sin_y, m->m[i][i]);
      *z = mathATan2(m->m[i][j], -m->m[i][k]);
    } else {
      *x = mathATan2(-m->m[k][j], m->m[j][j]);
      *y = mathATan2(sin_y, m->m[i][i]);
      *z = kZero;
    }
  } else {
    const float cos_y = mathSqrt(m->m[i][i] * m->m[i][i] + m->m[i][j] * m->m[i][j]);
    if (cos_y > kGimbalLock) {
      *x = mathATan2(m->m[j][k], m->m[k][k]);
      *y = mathATan2(-m->m[i][k], cos_y);
      *z = mathATan2(m->m[i][j], m->m[i][i]);
    } else {
      *x = mathATan2(-m->m[k][j], m->m[j][j]);
      *y = mathATan2(-m->m[i][k], cos_y);
      *z = kZero;
    }
  }
  if (order & kOddParity) {
    *x = -*x;
    *y = -*y;
    *z = -*z;
  }
  if (order & kRotatingFrame) {
    const float first = *x;
    *x = *z;
    *z = first;
  }
}
DETIP_NATIVE(sub_82929658, mathMtxToEuler);

// mathEulerToQuat(order, ai, aj, ah, out): the unit quaternion of the Euler angles for the order (Shoemake's
// Eul_ToQuat). Each half angle is wrapped to -pi..pi before its sine and cosine. The components land at out[i],
// out[j], out[k], then w, in that order; odd parity negates out[j] afterwards.
void mathEulerToQuat(uint32_t order, float ai, float aj, float ah, mlQuat* out) {
  float half_j = aj * kHalf;
  float half_i, half_h;
  if (order & kRotatingFrame) {
    half_i = ah * kHalf;
    half_h = ai * kHalf;
  } else {
    half_i = ai * kHalf;
    half_h = ah * kHalf;
  }
  if (order & kOddParity) {
    half_j = -half_j;
  }
  half_i = mathWrapAngle(half_i);
  half_j = mathWrapAngle(half_j);
  half_h = mathWrapAngle(half_h);
  const SinCos ti = SinCosOf(half_i);
  const SinCos tj = SinCosOf(half_j);
  const SinCos th = SinCosOf(half_h);

  const float cc = th.cos * ti.cos, cs = th.sin * ti.cos;
  const float sc = th.cos * ti.sin, ss = th.sin * ti.sin;
  const Axes axes = kAxisTable[order];
  float qi, qj, qk, qw;
  if (order & kRepeatedAxis) {
    qi = (sc + cs) * tj.cos;
    qj = (ss + cc) * tj.sin;
    qk = (cs - sc) * tj.sin;
    qw = (cc - ss) * tj.cos;
  } else {
    qi = sc * tj.cos - cs * tj.sin;
    qj = ss * tj.cos + cc * tj.sin;
    qk = cs * tj.cos - sc * tj.sin;
    qw = ss * tj.sin + cc * tj.cos;
  }
  float* const axis[3] = {&out->x, &out->y, &out->z};
  *axis[axes.i] = qi;
  *axis[axes.j] = qj;
  *axis[axes.k] = qk;
  out->w = qw;
  if (order & kOddParity) {
    *axis[axes.j] = -*axis[axes.j];
  }
}
DETIP_NATIVE(sub_829298C0, mathEulerToQuat);

// mathQuatToEuler(q, order, x, y, z) (name proposed): the Euler angles of the quaternion q for the order, through its
// matrix in a temporary (Shoemake's Eul_FromQuat).
void mathQuatToEuler(const mlQuat* q, uint32_t order, float* x, float* y, float* z) {
  mlMtx44 rotation;
  mathQuatToMtx(q, &rotation);
  mathMtxToEuler(&rotation, order, x, y, z);
}
DETIP_NATIVE(sub_82929A58, mathQuatToEuler);

}  // namespace detip::native::math

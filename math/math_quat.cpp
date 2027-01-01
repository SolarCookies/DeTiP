// math_quat, native: quaternions, (x, y, z, w) with w the real part.

#include "math/math_quat.h"

#include <bit>

#include "math/math_scalar.h"
#include "math/math_trig.h"
#include "core/native.h"

namespace detip::native::math {

namespace {

constexpr float kZero = 0.0f;                                     // 0x82000AC0
constexpr float kOne = 1.0f;                                      // 0x82000AB0
constexpr float kSlerpLimit = std::bit_cast<float>(0x3F7FFF58u);  // 0x82048194: 0.99999, the cosine past which slerp is a lerp

}  // namespace

// mathQuatDot(a, b) (name proposed): the four component dot product, summed from w and z down to x.
float mathQuatDot(const mlQuat* a, const mlQuat* b) {
  return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}
DETIP_NATIVE(sub_8292A808, mathQuatDot);

// mathQuatConjugate(q, out) (name proposed, the beta's mlQuatConjugate): (-x, -y, -z, w). Each component is read just
// before it is written, so out may be q.
void mathQuatConjugate(const mlQuat* q, mlQuat* out) {
  *out = {-q->x, -q->y, -q->z, q->w};
}
DETIP_NATIVE(sub_8292A840, mathQuatConjugate);

// mathQuatMul(a, b, out) (name proposed): the Hamilton product a * b. Every input is read before out is written, so
// out may be a or b.
void mathQuatMul(const mlQuat* a, const mlQuat* b, mlQuat* out) {
  const float ax = a->x, ay = a->y, az = a->z, aw = a->w;
  const float bx = b->x, by = b->y, bz = b->z, bw = b->w;
  const float x = aw * bx + ax * bw + ay * bz - az * by;
  const float y = aw * by + ay * bw + az * bx - ax * bz;
  const float z = aw * bz + az * bw + ax * by - ay * bx;
  const float w = aw * bw - ax * bx - ay * by - az * bz;
  *out = {x, y, z, w};
}
DETIP_NATIVE(sub_8292A870, mathQuatMul);

// Stage 1 not verified yet.
// mathQuatLerp(a, b, out, t) (name proposed): a * (1 - t) + b * t component by component, b taken negated when the two
// are more than half a turn apart (a negative dot product), and not normalised. Written w first, then x, y and z, each
// from components read just before, so out may be a or b.
void mathQuatLerp(const mlQuat* a, const mlQuat* b, mlQuat* out, float t) {
  const float aw = a->w, bw = b->w;
  const float one_minus_t = kOne - t;
  const float dot = a->x * b->x + a->y * b->y + a->z * b->z + aw * bw;
  const float b_t = dot < kZero ? -t : t;
  out->x = a->x * one_minus_t + b->x * b_t;
  out->y = a->y * one_minus_t + b->y * b_t;
  out->z = a->z * one_minus_t + b->z * b_t;
  out->w = aw * one_minus_t + bw * b_t;
}
DETIP_NATIVE(sub_8292A910, mathQuatLerp);

// mathQuatMultVec(q, v, out) (name proposed, the beta's mlQuatMultVec): v rotated by q, q * v * conjugate(q) written
// out. out may be v.
void mathQuatMultVec(const mlQuat* q, const mlVec* v, mlVec* out) {
  const float vx = v->x, vy = v->y, vz = v->z;
  const float qx = q->x, qy = q->y, qz = q->z, qw = q->w;
  const float tx = vz * qy + vx * qw - vy * qz;
  const float ty = qz * vx + vy * qw - qx * vz;
  const float tz = qx * vy + vz * qw - qy * vx;
  const float tw = qx * vx + qy * vy + vz * qz;
  out->x = qw * tx + qx * tw + qy * tz - qz * ty;
  out->y = qw * ty + qy * tw + qz * tx - qx * tz;
  out->z = qw * tz + qz * tw + qx * ty - qy * tx;
}
DETIP_NATIVE(sub_8292A9B0, mathQuatMultVec);

// Stage 1 not verified yet.
// mathQuatSet(out, x, y, z, w) (name proposed): out = (x, y, z, w).
void mathQuatSet(mlQuat* out, float x, float y, float z, float w) {
  *out = {x, y, z, w};
}
DETIP_NATIVE(sub_8292AA60, mathQuatSet);

// mathQuatSlerp(a, b, out, t) (name proposed): the spherical interpolation from a to b, the short way round (b taken
// negated for a negative dot product). Past a cosine of 0.99999 it is a plain lerp, not normalised. out is written x to
// w, each from components read just before, so out may be a or b.
void mathQuatSlerp(const mlQuat* a, const mlQuat* b, mlQuat* out, float t) {
  float scale_a = kOne - t;
  float cosine = a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
  float scale_b = t;
  if (cosine < kZero) {
    cosine = -cosine;
    scale_b = -t;
  }
  if (cosine < kSlerpLimit) {
    const float angle = mlTrigACos(cosine);
    const float inverse_sin = mathInvSqrt(kOne - cosine * cosine);
    scale_a = mathSin(angle * scale_a) * inverse_sin;
    scale_b = mathSin(angle * scale_b) * inverse_sin;
  }
  out->x = a->x * scale_a + b->x * scale_b;
  out->y = a->y * scale_a + b->y * scale_b;
  out->z = a->z * scale_a + b->z * scale_b;
  out->w = a->w * scale_a + b->w * scale_b;
}
DETIP_NATIVE(sub_8292AA78, mathQuatSlerp);

}  // namespace detip::native::math

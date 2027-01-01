// math_vec, native: vectors and quaternions of the math library, which takes its sources first and its destination
// last.

#include "math/math_vec.h"

#include <bit>

#include "math/math_scalar.h"
#include "math/math_scalar_b4.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::math {

namespace {

constexpr float kOne = 1.0f;                                         // 0x82000AB0
constexpr float kZeroLengthSq = std::bit_cast<float>(0x2EDBE6FEu);  // 0x820481DC: 1e-10, the squared length of a zero vector

}  // namespace

// mathQuatLengthSq(q): x^2 + y^2 + z^2 + w^2.
float mathQuatLengthSq(const mlQuat* q) {
  return q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w;
}
DETIP_NATIVE(sub_8292AB98, mathQuatLengthSq);

// mathQuatNormalize(in, out): in scaled to unit length. When its squared length is already within mathIsNearZero of
// 1, in is copied to out unchanged (nothing is written when out is in). out may be in.
void mathQuatNormalize(const mlQuat* in, mlQuat* out) {
  const float length_sq = mathQuatLengthSq(in);
  if (!mathIsNearZero(length_sq - kOne)) {
    const float inverse_length = mathInvSqrt(length_sq);
    *out = {in->x * inverse_length, in->y * inverse_length, in->z * inverse_length, inverse_length * in->w};
    return;
  }
  if (in != out) {
    *out = *in;
  }
}
DETIP_NATIVE(sub_8292ABC0, mathQuatNormalize);

// mathVecAdd(a, b, out): a + b. out may be a or b.
void mathVecAdd(const mlVec* a, const mlVec* b, mlVec* out) {
  *out = *a + *b;
}
DETIP_NATIVE(sub_8292AC98, mathVecAdd);

// mathVecCross(a, b, out): a x b. out may be a or b.
void mathVecCross(const mlVec* a, const mlVec* b, mlVec* out) {
  *out = Cross(*a, *b);
}
DETIP_NATIVE(sub_8292ACD0, mathVecCross);

// mathVecDot(a, b): a . b.
float mathVecDot(const mlVec* a, const mlVec* b) {
  return Dot(*a, *b);
}
DETIP_NATIVE(sub_8292AD10, mathVecDot);

// mathVecScale(in, out, scale): in * scale. out may be in.
void mathVecScale(const mlVec* in, mlVec* out, float scale) {
  *out = *in * scale;
}
DETIP_NATIVE(sub_8292AD38, mathVecScale);

// mathVecDistSq(a, b): the squared distance between a and b.
float mathVecDistSq(const mlVec* a, const mlVec* b) {
  return DistanceSq(*a, *b);
}
DETIP_NATIVE(sub_8292AD60, mathVecDistSq);

// mathVecLengthSq(v): x^2 + y^2 + z^2.
float mathVecLengthSq(const mlVec* v) {
  return LengthSq(*v);
}
DETIP_NATIVE(sub_8292AD98, mathVecLengthSq);

// mathVecSub(a, b, out): a - b. out may be a or b.
void mathVecSub(const mlVec* a, const mlVec* b, mlVec* out) {
  *out = *a - *b;
}
DETIP_NATIVE(sub_8292ADB8, mathVecSub);

// mathVecCopy(in, out): in copied to out.
void mathVecCopy(const mlVec* in, mlVec* out) {
  *out = *in;
}
DETIP_NATIVE(sub_8292ADF0, mathVecCopy);

// mathVecIsZero(v): whether the squared length of v is under 1e-10. A NaN is not zero.
bool mathVecIsZero(const mlVec* v) {
  return LengthSq(*v) < kZeroLengthSq;
}
DETIP_NATIVE(sub_8292AE10, mathVecIsZero);

// mathVecNegate(in, out): -in. out may be in.
void mathVecNegate(const mlVec* in, mlVec* out) {
  *out = -*in;
}
DETIP_NATIVE(sub_8292AE48, mathVecNegate);

// mathVecScaleAdd(a, b, scale, out): a * scale + b. out may be a or b.
void mathVecScaleAdd(const mlVec* a, const mlVec* b, float scale, mlVec* out) {
  *out = *a * scale + *b;
}
DETIP_NATIVE(sub_8292AE70, mathVecScaleAdd);

// mathVecScaleSub(a, b, scale, out): a * scale - b. out may be a or b.
void mathVecScaleSub(const mlVec* a, const mlVec* b, float scale, mlVec* out) {
  *out = *a * scale - *b;
}
DETIP_NATIVE(sub_8292AEA8, mathVecScaleSub);

// mathVecSet(out, x, y, z): out = (x, y, z).
void mathVecSet(mlVec* out, float x, float y, float z) {
  *out = {x, y, z};
}
DETIP_NATIVE(sub_8292AEE0, mathVecSet);

// mathVecZero(out): out = (0, 0, 0).
void mathVecZero(mlVec* out) {
  *out = {};
}
DETIP_NATIVE(sub_8292AEF0, mathVecZero);

// mathVecDist(a, b): the distance between a and b, through mathSqrt.
float mathVecDist(const mlVec* a, const mlVec* b) {
  return mathSqrt(DistanceSq(*a, *b));
}
DETIP_NATIVE(sub_8292AF08, mathVecDist);

// Stage 1 not verified yet.
// mathVecLength(v): the length of v, through mathSqrt.
float mathVecLength(const mlVec* v) {
  return mathSqrt(LengthSq(*v));
}
DETIP_NATIVE(sub_8292AF40, mathVecLength);

}  // namespace detip::native::math

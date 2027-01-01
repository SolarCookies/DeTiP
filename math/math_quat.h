#pragma once

// math_quat, native: quaternions, (x, y, z, w) with w the real part.

#include "ml/ml_types.h"

namespace detip::native::math {

using ml::mlQuat;
using ml::mlVec;

float mathQuatDot(const mlQuat* a, const mlQuat* b);
void mathQuatConjugate(const mlQuat* q, mlQuat* out);
void mathQuatMul(const mlQuat* a, const mlQuat* b, mlQuat* out);
void mathQuatLerp(const mlQuat* a, const mlQuat* b, mlQuat* out, float t);
void mathQuatMultVec(const mlQuat* q, const mlVec* v, mlVec* out);
void mathQuatSet(mlQuat* out, float x, float y, float z, float w);
void mathQuatSlerp(const mlQuat* a, const mlQuat* b, mlQuat* out, float t);

}  // namespace detip::native::math

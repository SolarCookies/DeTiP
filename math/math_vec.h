#pragma once

// math_vec, native: vectors and quaternions of the math library, which takes its sources first and its destination
// last.

#include "ml/ml_types.h"

namespace detip::native::math {

using ml::mlQuat;
using ml::mlVec;

float mathQuatLengthSq(const mlQuat* q);
void mathQuatNormalize(const mlQuat* in, mlQuat* out);
void mathVecAdd(const mlVec* a, const mlVec* b, mlVec* out);
void mathVecCross(const mlVec* a, const mlVec* b, mlVec* out);
float mathVecDot(const mlVec* a, const mlVec* b);
void mathVecScale(const mlVec* in, mlVec* out, float scale);
float mathVecDistSq(const mlVec* a, const mlVec* b);
float mathVecLengthSq(const mlVec* v);
void mathVecSub(const mlVec* a, const mlVec* b, mlVec* out);
void mathVecCopy(const mlVec* in, mlVec* out);
bool mathVecIsZero(const mlVec* v);
void mathVecNegate(const mlVec* in, mlVec* out);
void mathVecScaleAdd(const mlVec* a, const mlVec* b, float scale, mlVec* out);
void mathVecScaleSub(const mlVec* a, const mlVec* b, float scale, mlVec* out);
void mathVecSet(mlVec* out, float x, float y, float z);
void mathVecZero(mlVec* out);
float mathVecDist(const mlVec* a, const mlVec* b);
float mathVecLength(const mlVec* v);

}  // namespace detip::native::math

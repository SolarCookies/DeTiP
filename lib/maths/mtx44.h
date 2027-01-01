#pragma once

// mtx44, native: the maths library's 4x4 matrices, row vectors (a point times the matrix).

#include "ml/ml_types.h"

namespace detip::native::maths {

using ml::mlMtx44;
using ml::mlQuat;

// MTX44_IDENTITY (0x820482A0): the identity matrix, a skeleton's origin until it is given one.
const mlMtx44* Mtx44Identity();

void mtx44Concat(const mlMtx44* a, const mlMtx44* b, mlMtx44* out);
void mtx44Quat(mlMtx44* out, const mlQuat* q);

}  // namespace detip::native::maths

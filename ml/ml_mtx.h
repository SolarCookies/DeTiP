#pragma once

// ml_mtx, native: 4x4 matrices. Row vectors, v' = v * M, the translation in row 3.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlMtxMultVec(const mlMtx44* m, const mlVec* v, mlVec* out);
void mlMtxMultVecProject(const mlMtx44* m, const mlVec* v, mlVec* out);
void mlMtxTrans(mlMtx44* m, float x, float y, float z);
void mlMtxOrthoOffCenter(mlMtx44* out, float top, float bottom, float left, float right, float z_near, float z_far);
void mlMtxScaleEulerTranslate(mlMtx44* out, float sx, float sy, float sz, float pitch, float yaw, float roll, float tx, float ty, float tz);
void mlMtxScaleQuatTranslate(mlMtx44* out, float sx, float sy, float sz, float qx, float qy, float qz, float qw, float tx, float ty, float tz);

}  // namespace detip::native::ml

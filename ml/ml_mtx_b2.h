#pragma once

// ml_mtx_b2, native: rotation matrices from angles and back, and points through a matrix.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlMtxRotationPYR(mlMtx44* out, const mlRot_s* rotation);
void mlMtxGetYPR(const mlMtx44* m, mlRot_s* out);
void mlMtxRotationAxisSinCos(mlMtx44* out, uint32_t axis, float s, float c);
void mlMtxRotationAxis(mlMtx44* out, uint32_t axis, float angle);
void mlVec3TransformCoord6(const mlMtx44* m, const mlVec* points, mlVec* out);
void mlVec3TransformCoord(const mlMtx44* m, const mlVec* v, mlVec* out);
void mlVec4Transform(const mlMtx44* m, const mlVec4* v, mlVec4* out);

}  // namespace detip::native::ml

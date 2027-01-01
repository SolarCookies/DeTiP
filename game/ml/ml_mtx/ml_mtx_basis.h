#pragma once

// ml_mtx_basis, native: basis matrices, a rotation and scale with a translation, built and taken apart.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlMtxBasisMulVecRotOnly(const mlMtx44* basis, const mlVec* in, mlVec* out);
void mlMtxBasisGetRot(const mlMtx44* basis, mlRot_s* rot);
void mlMtxBasisConstruct(mlMtx44* out, const mlVec* position, const mlRot_s* rotation, const mlQuat* quat, const mlVec* scale);

}  // namespace detip::native::ml

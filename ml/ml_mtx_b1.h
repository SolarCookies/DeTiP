#pragma once

// ml_mtx_b1, native: matrices, their basis (the first three rows) and building one from a translation, a rotation and
// a scale.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlMtxBasisMeRescale(mlMtx44* m);
void mlMtxBasisZeroRotation(mlMtx44* m);
void mlMtxFromTransRotScale(mlMtx44* out, mlMtx44* inverse, const mlVec* trans, const mlRot_s* rot, const mlVec* scale);

}  // namespace detip::native::ml

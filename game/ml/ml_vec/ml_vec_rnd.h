#pragma once

// ml_vec_rnd, native: random vectors from the global generator.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlVecRndInBox(mlVec* out, const mlVec* min, const mlVec* max);
void mlVecRndInXZCircle(mlVec* out, const mlVec* centre, float innerRadius, float outerRadius);

}  // namespace detip::native::ml

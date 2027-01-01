#pragma once

// ml_vec_angle, native: vector lengths.

#include "ml/ml_types.h"

namespace detip::native::ml {

float mlVecMeNormalize(mlVec* v);
float mlVecMeSetLength(mlVec* v, float length);

}  // namespace detip::native::ml

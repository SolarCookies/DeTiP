#pragma once

// ml_vec, native: vectors.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlVec4Lerp(mlVec4* out, const mlVec4* a, const mlVec4* b, float t);
void mlVec3Cross(mlVec* out, const mlVec* a, const mlVec* b);

}  // namespace detip::native::ml

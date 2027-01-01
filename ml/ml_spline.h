#pragma once

// ml_spline, native: splines through float keys and points.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

float mlSplineCatmullRom(uint32_t count, float t, const float* keys, int32_t looped);
void mlVecQuadraticBezier(mlVec* out, float t, const mlVec* a, const mlVec* b, const mlVec* c);

}  // namespace detip::native::ml

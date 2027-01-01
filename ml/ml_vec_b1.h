#pragma once

// ml_vec_b1, native: vectors, the angles of the direction from one point to another.

#include "ml/ml_types.h"

namespace detip::native::ml {

bool mlVecGetPitchYawTo(const mlVec* from, const mlVec* to, float* pitch, float* yaw);
bool mlVecGetYawTo(const mlVec* from, const mlVec* to, float* yaw);

}  // namespace detip::native::ml

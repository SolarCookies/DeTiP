#pragma once

// ml_yaw, native: turning and moving vectors by a yaw about the y axis.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlVecMeAddYawDist(mlVec* v, float yaw, float distance);
void mlVecRotateYaw(mlVec* out, const mlVec* in, float yaw);

}  // namespace detip::native::ml

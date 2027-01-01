#pragma once

// ml_rot, native: pitch, yaw and roll (mlRot_s) wrapped to -pi..pi.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlRotSubWrapped(mlRot_s* out, const mlRot_s* a, const mlRot_s* b);
void mlRotWrap(mlRot_s* rotation);
bool mlRotIsNear(const mlRot_s* a, const mlRot_s* b, float tolerance);

}  // namespace detip::native::ml

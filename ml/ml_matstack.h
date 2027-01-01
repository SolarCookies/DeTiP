#pragma once

// ml_matstack, native: the matrix stack's position, rotation and scale applied to its top matrix in one call.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

void matStackPosRotScale(const mlVec* position, const mlRot_s* rotation, uint32_t unused, const mlVec* scale);
void matStackInversePosRot(const mlVec* position, const mlRot_s* rotation);

}  // namespace detip::native::ml

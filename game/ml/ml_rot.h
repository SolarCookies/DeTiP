#pragma once

// ml_rot, native: rotations as pitch, yaw and roll.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

int32_t mlRotIsZero(const mlRot_s* rot);

}  // namespace detip::native::ml

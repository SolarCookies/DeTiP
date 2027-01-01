#pragma once

// ml_range, native: ranges a value moves within, three to a vector (the particle frame animation uses them). A range is
// an mlFloatPingPong_s (its limits, the rate the value moves at, the value and flags).

#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::ml {

void mlRangeVecSet(mlVecPingPong_s* ranges, const mlRot_s* a, const mlRot_s* b);

}  // namespace detip::native::ml

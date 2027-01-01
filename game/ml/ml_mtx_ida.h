#pragma once

// ml mtx (from the IDB), native (stage 2): mlMtxPerspective (retail 0x82247408, never decompiled in stage 1
// game/ml/ml_mtx.cpp, converted straight from the IDB).

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlMtxPerspective(mlMtx44* out, float fovY, float aspect, float nearZ, float farZ);

}  // namespace detip::native::ml

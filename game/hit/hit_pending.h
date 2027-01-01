#pragma once

// hit, native: functions the hit module calls that have no native version yet (decompiled in
// stage 1 game/ml/ml_intersect.cpp). Declared only.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

// mlIntersectMovingSphereWithTriangle(v0, v1, v2, centre, vel, radius, normal, time) (sub_82244780): whether the sphere
// moving from centre by vel meets the triangle within the move; normal is the contact's and time its share of the move.
int32_t mlIntersectMovingSphereWithTriangle(const mlVec* v0, const mlVec* v1, const mlVec* v2, const mlVec* centre, const mlVec* vel, float radius, mlVec* normal, float* time);

}  // namespace detip::native::ml

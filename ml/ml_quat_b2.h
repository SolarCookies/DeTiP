#pragma once

// ml_quat_b2, native: quaternions from and to pitch, yaw and roll and rotation matrices, and vectors rotated by them.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlQuatFromRotPYR(mlQuat* out, const mlRot_s* rotation);
void mlQuatMultVec(const mlQuat* q, const mlVec* v, mlVec* out);
void mlQuatFromMtx(mlQuat* out, const mlMtx44* m);
void mlQuatGetRotPYR(const mlQuat* q, mlRot_s* out);

}  // namespace detip::native::ml

#pragma once

// ml_rotate, native: vectors turned by rotations and placed relative to other points.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlVecAddYawDist(mlVec* out, const mlVec* in, float yaw, float distance);
void mlVecRotateByRot(mlVec* out, const mlRot_s* rot, const mlVec* in);
void mlVecRotateByRotMtx(mlVec* out, const mlRot_s* rot, const mlVec* in);
void mlVecGetPitchRollToYaw(const mlVec* dir, float yaw, float* pitch, float* roll);
void mlVecMovePosAndRotRelativeToPoint(mlVec* dst_pos, mlRot_s* dst_pyr, const mlVec* start_pos, const mlRot_s* start_pyr, const mlVec* relative_pos, const mlRot_s* relative_pyr);

}  // namespace detip::native::ml

#pragma once

// ml_pitch_yaw, native: directions as pitch and yaw, and the angles between them. Yaw turns about y from +z towards
// +x; pitch is the angle below the horizontal, so a positive pitch points towards -y.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlVec2FromAngle(float* out, float angle, float length);
bool mlVecGetPitchYaw(const mlVec* dir, float* pitch, float* yaw);
bool mlVecGetYaw(const mlVec* dir, float* yaw);
bool mlVecGetPitch(const mlVec* dir, float* pitch);
float mlVecAngleBetween(const mlVec* a, const mlVec* b);
void mlVecFromPitchYawRad(mlVec* v, float pitch, float yaw, float length);

}  // namespace detip::native::ml

// ml_pitch_yaw, native: directions as pitch and yaw, and the angles between them.
//
// Yaw turns about y from +z towards +x. Pitch is the angle below the horizontal: a positive pitch points towards -y.

#include "ml/ml_pitch_yaw.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "math/math_trig.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

namespace {

constexpr float kEpsilon = std::bit_cast<float>(0x3456BF95u);        // 0x82161288: 2e-7, below which a component counts as 0
constexpr float kLengthEpsilon = std::bit_cast<float>(0x358637BDu);  // 0x82161240: 1e-6, the smallest product of lengths

}  // namespace

// mlVec2FromAngle(out, angle, length): the two floats (cos(angle), sin(angle)) * length.
void mlVec2FromAngle(float* out, float angle, float length) {
  const float s = math::mathSin(angle);
  const float c = math::mathCos(angle);
  out[0] = c * length;
  out[1] = s * length;
}
DETIP_NATIVE(sub_8224AB50, mlVec2FromAngle);

// mlVecGetPitchYaw(dir, pitch, yaw): the pitch and yaw of dir. Returns false, with 0 for the angle it cannot find,
// when dir has no horizontal part (yaw and pitch are then both cleared first) or is too short to have a pitch, in
// which case pitch is 0 whatever the yaw. A NaN component counts as 0 for those tests.
bool mlVecGetPitchYaw(const mlVec* dir, float* pitch, float* yaw) {
  bool found = true;
  float horizontal = 0.0f;
  if (std::fabs(dir->x) > kEpsilon || std::fabs(dir->z) > kEpsilon) {
    horizontal = LengthXZ(*dir);
    *yaw = math::mathATan2(dir->x, dir->z);
  } else {
    *yaw = 0.0f;
    *pitch = 0.0f;
    found = false;
  }
  if (!(std::fabs(dir->y) > kEpsilon || std::fabs(horizontal) > kEpsilon)) {
    *pitch = 0.0f;
    return false;
  }
  *pitch = math::mathATan2(-dir->y, horizontal);
  return found;
}
DETIP_NATIVE(sub_8224AE30, mlVecGetPitchYaw);

// mlVecGetYaw(dir, yaw): the yaw of dir, or false and 0 when it has no horizontal part.
bool mlVecGetYaw(const mlVec* dir, float* yaw) {
  const float x = dir->x;
  const float z = dir->z;
  if (std::fabs(x) > kEpsilon || std::fabs(z) > kEpsilon) {
    *yaw = math::mathATan2(x, z);
    return true;
  }
  *yaw = 0.0f;
  return false;
}
DETIP_NATIVE(sub_8224AF28, mlVecGetYaw);

// mlVecGetPitch(dir, pitch): the pitch of dir, or false and 0 when it is too short to have one.
bool mlVecGetPitch(const mlVec* dir, float* pitch) {
  const float y = dir->y;
  const float horizontal = LengthXZ(*dir);
  if (std::fabs(y) > kEpsilon || std::fabs(horizontal) > kEpsilon) {
    *pitch = math::mathATan2(-y, horizontal);
    return true;
  }
  *pitch = 0.0f;
  return false;
}
DETIP_NATIVE(sub_8224AFB0, mlVecGetPitch);

// mlVecAngleBetween(a, b): the angle between a and b in radians, mlTrigACos of their dot product over their lengths.
// Returns 0 when the lengths multiply to under 1e-6; the divisor is never less than |dot|, so rounding cannot take
// the cosine past 1.
float mlVecAngleBetween(const mlVec* a, const mlVec* b) {
  const float dot = Dot(*a, *b);
  float lengths = Length(*a) * Length(*b);
  if (lengths < kLengthEpsilon) {
    return 0.0f;
  }
  lengths = std::max(lengths, std::fabs(dot));
  return math::mlTrigACos(dot / lengths);
}
DETIP_NATIVE(sub_8224B0C8, mlVecAngleBetween);

// mlVecFromPitchYawRad(v, pitch, yaw, length): adds to v the direction of pitch and yaw at length, so v moves
// (cos(pitch) * sin(yaw), -sin(pitch), cos(pitch) * cos(yaw)) * length.
void mlVecFromPitchYawRad(mlVec* v, float pitch, float yaw, float length) {
  const float sin_pitch = math::mathSin(pitch);
  const float cos_pitch = math::mathCos(pitch);
  const float sin_yaw = math::mathSin(yaw);
  const float cos_yaw = math::mathCos(yaw);
  const float horizontal = cos_pitch * length;
  *v += {horizontal * sin_yaw, -sin_pitch * length, horizontal * cos_yaw};
}
DETIP_NATIVE(sub_8224B280, mlVecFromPitchYawRad);

}  // namespace detip::native::ml

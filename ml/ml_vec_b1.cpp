// ml_vec_b1, native: vectors, the angles of the direction from one point to another.

#include "ml/ml_vec_b1.h"

#include "ml/ml_pitch_yaw.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

namespace {

}  // namespace

// mlVecGetPitchYawTo(from, to, pitch, yaw): mlVecGetPitchYaw of to - from. Returns what it returns: false, with the
// angles 0, for a direction too short to have them. Proposed name.
bool mlVecGetPitchYawTo(const mlVec* from, const mlVec* to, float* pitch, float* yaw) {
  const mlVec delta = *to - *from;
  return mlVecGetPitchYaw(&delta, pitch, yaw);
}
DETIP_NATIVE(sub_822461B8, mlVecGetPitchYawTo);

// mlVecGetYawTo(from, to, yaw): mlVecGetYaw of to - from. Returns what it returns: false, with the yaw 0, for a
// direction with no horizontal length. Proposed name.
bool mlVecGetYawTo(const mlVec* from, const mlVec* to, float* yaw) {
  const mlVec delta = *to - *from;
  return mlVecGetYaw(&delta, yaw);
}
DETIP_NATIVE(sub_82246220, mlVecGetYawTo);

}  // namespace detip::native::ml

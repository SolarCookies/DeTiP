// ml_rot, native: rotations as pitch, yaw and roll.

#include "game/ml/ml_rot.h"

#include "game/ml/ml_angle.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

}  // namespace

// mlRotIsZero(rot): 1 when pitch, yaw and roll are each a whole number of turns (mlAngleAreEqual with 0), else 0.
// Stops at the first angle that is not.
int32_t mlRotIsZero(const mlRot_s* rot) {
  if (mlAngleAreEqual(rot->p, 0.0f) == 0) {
    return 0;
  }
  if (mlAngleAreEqual(rot->y, 0.0f) == 0) {
    return 0;
  }
  return mlAngleAreEqual(rot->r, 0.0f) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8224A658, mlRotIsZero);

}  // namespace detip::native::ml

// support_pad, native: pad stick input turned to be relative to the camera.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/support/support_core.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

// supportPadTranslateStickInputToBeCameraRelative(stick, cameraDir): the stick (x, y) turned by the camera's yaw (less a
// quarter turn), keeping its length clamped to 1: the result's z goes to x and its x to y. A centred stick is left
// alone.
void supportPadTranslateStickInputToBeCameraRelative(float* stick, const ml::mlVec* cameraDir) {
  const float x = stick[0];
  const float y = stick[1];
  float length = std::sqrt(x * x + y * y);
  if (length == 0.0f) {
    return;
  }
  length = std::min(length, 1.0f);
  float angle = 0.0f;
  if (!(x == 0.0f && y == 0.0f)) {
    angle = math::mathATan2(y, x);
  }
  float yaw = 0.0f;
  ml::mlVecGetYaw(cameraDir, &yaw);
  ml::mlVec vec{};
  vec = {};
  const float turn = (yaw - ml::kHalfPi) + angle;
  ml::mlVecMeAddYawDist(&vec, turn, length);
  stick[0] = vec.z;
  stick[1] = vec.x;
}
DETIP_NATIVE(sub_8228CEE8, supportPadTranslateStickInputToBeCameraRelative);

}  // namespace detip::native::support

// turningcircle_inst, native: an actor's turning circles.

#include "game/turningcircle/turningcircle.h"

#include <algorithm>

#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"
#include "core/native.h"

namespace detip::native::turningcircle {

namespace {

namespace fpu = ml::fpu;

constexpr float kDefaultRadius = 10.0f;  // 0x8210A9F4
constexpr float kSteps = 5.0f;           // 0x820E6E90

}  // namespace

// turningCircleGetRadiusData(circles, gait, direction): the radius data of the gait (1 and 3 share theirs) and the
// direction, null for one there is none of: swimming fast or slow, else walking, running or tiptoeing.
turningCircleRadius_s* turningCircleGetRadiusData(turningCircleInst_s* circles, int32_t gait, int32_t direction) {
  if (gait == 2) {
    return direction == 3 ? &circles->swimfast : &circles->swimslow;
  }
  if (gait != 1 && gait != 3) {
    return nullptr;
  }
  if (direction == 2) {
    return &circles->walk;
  }
  if (direction == 3) {
    return &circles->run;
  }
  if (direction == 1) {
    return &circles->tiptoe;
  }
  return nullptr;
}
DETIP_NATIVE(sub_825AD388, turningCircleGetRadiusData);

// turningCircleGetRadiusForAnim(data, speed): the radius at the speed: the speed mapped from the data's range onto five
// steps and the step radii interpolated, the last from step 4 on; 10 without data.
float turningCircleGetRadiusForAnim(const turningCircleRadius_s* data, float speed) {
  if (data == nullptr) {
    return kDefaultRadius;
  }
  const float mapped = ml::mlMap(speed, data->animSpeedMin, data->animSpeedMax, 0.0f, kSteps);
  const double step = std::max(0.0f, mapped);
  const int32_t index = fpu::ConvertToInt32TowardZero(step);
  if (index >= 4) {
    return data->radius[4];
  }
  const float index_float = static_cast<float>(index);
  const float from = data->radius[index];
  const float fraction = static_cast<float>(step - static_cast<double>(index_float));
  return from + (data->radius[index + 1] - from) * fraction;
}
DETIP_NATIVE(sub_825AD3F0, turningCircleGetRadiusForAnim);

}  // namespace detip::native::turningcircle

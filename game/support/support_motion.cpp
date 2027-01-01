// support_motion, native: a velocity steered toward a target velocity by Euler integration: the acceleration toward
// it (clamped), and the settle that stops at the target instead of overshooting it.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_core_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr float kTimeStep = 1.0f / 60.0f;     // 0x82161294 (0x3C888889)
constexpr float kSettleEpsilon = 1.0e-5f;     // 0x821613DC (0x3727C5AC)

// One component of the clamped acceleration: gain * delta, held within [-limit, limit] by two fsel.
float ClampedAccel(float gain, float limit, float delta) {
  const float negLimit = -limit;
  const float scaled = gain * delta;
  return std::min(std::max(negLimit, scaled), limit);
}

// One component of the settle: the target when the new value crossed it from the old one or is within epsilon of it,
// else the new value.
float Settle(float target, float old, float now, float epsilon) {
  if (old < target && now > target) {
    return target;
  }
  if (old > target && now < target) {
    return target;
  }
  if (std::fabs(now - target) < epsilon) {
    return target;
  }
  return now;
}

// The position update the integration is given: the guest's nullsub_1 (8249E9D0), which does nothing.
void PostUpdatePositionNull(void* data, const ml::mlVec* old, ml::mlVec* now) {
  static_cast<void>(data);
  static_cast<void>(old);
  static_cast<void>(now);
}

}  // namespace

// supportMotionUpdateVelocity(velocity, target, gain, limit, slowGain, scene): velocity steered toward target over the
// scene's time steps, with an acceleration of gain per unit of difference (slowGain when target is the slower of the
// two) clamped to limit. The integration data and its zero position are locals, as the original keeps them in its
// frame.
void supportMotionUpdateVelocity(ml::mlVec* velocity, const ml::mlVec* target, float gain, float limit, float slowGain, app::appScene_s* scene) {
  const float velocityYY = velocity->y * velocity->y;
  const float targetYY = target->y * target->y;
  const float velocityXY = velocityYY + velocity->x * velocity->x;
  const float targetXY = targetYY + target->x * target->x;
  const float velocityLength = std::sqrt(velocityXY + velocity->z * velocity->z);
  const float targetLength = std::sqrt(targetXY + target->z * target->z);
  if (targetLength < velocityLength) {
    gain = slowGain;
  }
  supportMotionEulerData_s data{};
  ml::mlVec position{};
  data.gain = gain;
  const uint32_t steps = app::appSceneGetTimeSteps(scene);
  data.target = *target;
  data.limit = limit;
  position = {};
  ml::mlMotionEulerIntegrateVec(velocity, &position, velocity, &position, kTimeStep, steps, &meEulerIntegrateVecAccelFunc, &meEulerIntegrateVecPostUpdateVelocityFunc, &PostUpdatePositionNull, &data);
}
DETIP_NATIVE(sub_8228CBC8, supportMotionUpdateVelocity);

// meEulerIntegrateVecAccelFunc(data, velocity, position, accel): the acceleration toward data's target velocity, gain
// times (target minus velocity) per component, clamped to data's limit.
void meEulerIntegrateVecAccelFunc(void* data, const ml::mlVec* velocity, const ml::mlVec* position, ml::mlVec* accel) {
  static_cast<void>(position);
  const supportMotionEulerData_s* motion = static_cast<const supportMotionEulerData_s*>(data);
  const ml::mlVec gap = motion->target - *velocity;
  *accel = {ClampedAccel(motion->gain, motion->limit, gap.x), ClampedAccel(motion->gain, motion->limit, gap.y), ClampedAccel(motion->gain, motion->limit, gap.z)};
}
DETIP_NATIVE(sub_8228CC98, meEulerIntegrateVecAccelFunc);

// meEulerIntegrateVecPostUpdateVelocityFunc(data, velocityOld, velocityNew): each component of the new velocity
// settles on data's target when it reached or passed it (or is within 1e-5 of it).
void meEulerIntegrateVecPostUpdateVelocityFunc(void* data, const ml::mlVec* velocityOld, ml::mlVec* velocityNew) {
  const supportMotionEulerData_s* motion = static_cast<const supportMotionEulerData_s*>(data);
  velocityNew->x = Settle(motion->target.x, velocityOld->x, velocityNew->x, kSettleEpsilon);
  velocityNew->y = Settle(motion->target.y, velocityOld->y, velocityNew->y, kSettleEpsilon);
  velocityNew->z = Settle(motion->target.z, velocityOld->z, velocityNew->z, kSettleEpsilon);
}
DETIP_NATIVE(sub_8228CD48, meEulerIntegrateVecPostUpdateVelocityFunc);

}  // namespace detip::native::support

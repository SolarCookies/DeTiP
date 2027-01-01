// ml_motion_euler, native: motion integrated by Euler's method, the velocity first, then the position by the mean of
// the old and new velocities.

#include "core/native.h"
#include "game/ml/ml_rest.h"
#include "ml/ml_vec_ops.h"

#pragma clang fp contract(off)

namespace detip::native::ml {

// mlMotionEulerIntegrateVec(velocityResult, positionResult, velocityOld, positionOld, timeStep, numTimeSteps, accelFunc,
// postVelocityUpdateFunc, postPositionUpdateFunc, data): numTimeSteps steps: the acceleration asked for, the velocity
// moved on by it and handed to the post velocity call, the position moved by the mean of the two velocities. No step
// (or a zero time step) copies the old values. Retail calls the support module's two calls directly (the only ones ever
// passed); natively the passed calls are made, and the position call is never made, as in retail.
void mlMotionEulerIntegrateVec(mlVec* velocityResult, mlVec* positionResult, const mlVec* velocityOld, const mlVec* positionOld, float timeStep, uint32_t numTimeSteps, mlMotionAccelFunc accelFunc, mlMotionPostUpdateVelocityFunc postVelocityUpdateFunc, [[maybe_unused]] mlMotionPostUpdatePositionFunc postPositionUpdateFunc, void* data) {
  if (numTimeSteps == 0 || timeStep == 0.0f) {
    *velocityResult = *velocityOld;
    *positionResult = *positionOld;
    return;
  }
  const float halfStep = timeStep * 0.5f;
  mlVec velocity = *velocityOld;
  mlVec position = *positionOld;
  mlVec newVelocity;
  mlVec accel;
  int32_t steps = static_cast<int32_t>(numTimeSteps);
  do {
    --steps;
    accelFunc(data, &velocity, &position, &accel);
    newVelocity = velocity + accel * timeStep;
    postVelocityUpdateFunc(data, &velocity, &newVelocity);
    position += (velocity + newVelocity) * halfStep;
    velocity = newVelocity;
  } while (steps != 0);
  *velocityResult = velocity;
  *positionResult = position;
}
DETIP_NATIVE(sub_822462E0, mlMotionEulerIntegrateVec);

}  // namespace detip::native::ml

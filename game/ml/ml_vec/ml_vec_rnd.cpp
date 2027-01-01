// ml_vec_rnd, native: random vectors from the global generator.

#include "game/ml/ml_vec/ml_vec_rnd.h"

#include <cstdint>

#include "game/ml/ml_rnd/ml_rnd.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

// A random value in low..high.
float RndInRange(float low, float high) {
  uint32_t* seed = mlRndGetGlobalPtr();
  const float span = high - low;
  const float unit = mlRndInstStepOneToTwo(seed) - 1.0f;
  return low + span * unit;
}

}  // namespace

// mlVecRndInBox(out, min, max): a random point in the box min..max, a component at a time.
void mlVecRndInBox(mlVec* out, const mlVec* min, const mlVec* max) {
  out->x = RndInRange(min->x, max->x);
  out->y = RndInRange(min->y, max->y);
  out->z = RndInRange(min->z, max->z);
}
DETIP_NATIVE(sub_8224B718, mlVecRndInBox);

// Stage 1 not verified yet.
// mlVecRndInXZCircle(out, centre, innerRadius, outerRadius): a random point on the ground plane around centre, at a
// random yaw and a random distance in 0..outerRadius. innerRadius is not read in retail. centre may be out.
void mlVecRndInXZCircle(mlVec* out, const mlVec* centre, [[maybe_unused]] float innerRadius, float outerRadius) {
  uint32_t* seed = mlRndGetGlobalPtr();
  const float distance_unit = mlRndInstStepOneToTwo(seed);
  seed = mlRndGetGlobalPtr();
  const float distance = (distance_unit - 1.0f) * outerRadius;
  const float yaw_unit = mlRndInstStepOneToTwo(seed);
  *out = {};
  const float yaw = (yaw_unit - 1.0f) * ml::kTwoPi;
  mlVecMeAddYawDist(out, yaw, distance);
  *out += *centre;
}
DETIP_NATIVE(sub_8224B830, mlVecRndInXZCircle);

}  // namespace detip::native::ml

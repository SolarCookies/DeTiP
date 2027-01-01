// ml_rnd_clock, native: a countdown that restarts from a random time in a range, and random angles.

#include "game/ml/ml_rnd/ml_rnd_clock.h"

#include <cstdint>

#include "game/ml/ml_angle.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "ml/ml_constants.h"
#include "core/native.h"

namespace detip::native::ml {

// mlRndAngle(lower, upper): a random angle between lower and upper from the global generator. When lower is above
// upper the range passes 0: lower - 2pi..upper, wrapped to -pi..pi (mlAngleModPI, inlined). Equal bounds, or a NaN,
// give lower without stepping the generator.
float mlRndAngle(float lower, float upper) {
  if (lower > upper) {
    const float low = lower - ml::kTwoPi;
    uint32_t* seed = mlRndGetGlobalPtr();
    const float span = upper - low;
    const float unit = mlRndInstStepOneToTwo(seed) - 1.0f;
    return angle::ModPI(low + span * unit);
  }
  if (lower < upper) {
    uint32_t* seed = mlRndGetGlobalPtr();
    const float span = upper - lower;
    const float unit = mlRndInstStepOneToTwo(seed) - 1.0f;
    return lower + span * unit;
  }
  return lower;
}
DETIP_NATIVE(sub_82249940, mlRndAngle);

}  // namespace detip::native::ml

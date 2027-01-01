// ml_rnd, native: random numbers from the global generator.

#include "game/ml/ml_rnd/ml_rnd.h"

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

constexpr float kRangeSize = 5.0f;  // 0x820E6E90

thread_local uint32_t g_globalSeed = 0;

}  // namespace

// mlRndGetGlobalPtr(): the calling thread's seed.
uint32_t* mlRndGetGlobalPtr() {
  return &g_globalSeed;
}

// stage 1 not verified yet
// mlRndIntRangeExluding_Single(min, max, ignoreThis): a random integer in 1..6 that is not ignoreThis: one of 1..5,
// moved up past ignoreThis when at or above it. Retail has min and max folded in as 1 and 6 and does not read them.
int32_t mlRndIntRangeExluding_Single([[maybe_unused]] int32_t min, [[maybe_unused]] int32_t max, int32_t ignoreThis) {
  uint32_t* seed = mlRndGetGlobalPtr();
  const float unit = mlRndInstStepOneToTwo(seed) - 1.0f;
  const int32_t value = fpu::ConvertToInt32TowardZero(unit * kRangeSize + 1.0f);
  return value < ignoreThis ? value : static_cast<int32_t>(static_cast<uint32_t>(value) + 1u);
}
DETIP_NATIVE(sub_8224A4A0, mlRndIntRangeExluding_Single);

}  // namespace detip::native::ml

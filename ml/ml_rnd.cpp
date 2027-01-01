// ml_rnd, native: random numbers from a linear congruential generator the caller keeps.

#include "ml/ml_rnd.h"

#include <bit>

#include "core/native.h"

namespace detip::native::ml {

namespace {

constexpr uint32_t kMultiplier = 1664525;   // 0x0019660D
constexpr uint32_t kIncrement = 1013904223;  // 0x3C6EF35F
constexpr uint32_t kMantissa = 0x007FFFFF;
constexpr uint32_t kOneExponent = 0x3F800000;

}  // namespace

// mlRndInstFloat(seed, chance): steps the generator and returns whether its next value, a float in 0..1 from the
// seed's low 23 bits, is at most chance. A NaN chance passes.
bool mlRndInstFloat(uint32_t* seed, float chance) {
  const uint32_t next = *seed * kMultiplier + kIncrement;
  *seed = next;
  const float value = std::bit_cast<float>((next & kMantissa) | kOneExponent) - 1.0f;
  return !(value > chance);
}
DETIP_NATIVE(sub_82249C98, mlRndInstFloat);

}  // namespace detip::native::ml

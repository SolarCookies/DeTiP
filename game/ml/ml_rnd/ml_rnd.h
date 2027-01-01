#pragma once

// ml_rnd, native: the global random number generator and the random numbers drawn from it.
//
// Each thread has its own seed (mlRndGetGlobalPtr). A step is the linear congruential generator
// seed * 1664525 + 1013904223; its low 23 bits under the exponent of 1.0 give a float in 1..2, and minus 1.0 a float in
// 0..1, as the guest's callers inline it.

#include <bit>
#include <cstdint>

namespace detip::native::ml {

namespace rnd {

constexpr uint32_t kMultiplier = 1664525;    // 0x0019660D
constexpr uint32_t kIncrement = 1013904223;  // 0x3C6EF35F
constexpr uint32_t kMantissa = 0x007FFFFF;
constexpr uint32_t kOneExponent = 0x3F800000;

}  // namespace rnd

// mlRndGetGlobalPtr(): the calling thread's seed. The guest keeps a table indexed by the thread id; natively each
// thread owns its seed.
uint32_t* mlRndGetGlobalPtr();

// The seed stepped once, stored back, and its next value as a float in 1..2. The caller subtracts 1.0 itself.
inline float mlRndInstStepOneToTwo(uint32_t* seed) {
  const uint32_t next = *seed * rnd::kMultiplier + rnd::kIncrement;
  *seed = next;
  return std::bit_cast<float>((next & rnd::kMantissa) | rnd::kOneExponent);
}

// The calling thread's seed stepped once; its new value.
inline uint32_t NextRandomSeed() {
  uint32_t* const seed = mlRndGetGlobalPtr();
  *seed = *seed * rnd::kMultiplier + rnd::kIncrement;
  return *seed;
}

// The float in 0..1 (never 1) that a seed's low 23 bits make.
inline float RandomUnit(uint32_t seed) {
  return std::bit_cast<float>((seed & rnd::kMantissa) | rnd::kOneExponent) - 1.0f;
}

// The calling thread's next random float in 0..1 (never 1).
inline float RandomUnit() {
  return RandomUnit(NextRandomSeed());
}

int32_t mlRndIntRangeExluding_Single(int32_t min, int32_t max, int32_t ignoreThis);

}  // namespace detip::native::ml

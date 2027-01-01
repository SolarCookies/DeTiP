#pragma once

// ml_rnd, native: random numbers from a linear congruential generator the caller keeps.

#include <cstdint>

namespace detip::native::ml {

bool mlRndInstFloat(uint32_t* seed, float chance);

}  // namespace detip::native::ml

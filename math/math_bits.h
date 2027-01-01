#pragma once

// math_bits, native: bit arrays, the most significant bit of each byte first.

#include <cstdint>

namespace detip::native::math {

void mathBitSet(uint8_t* bits, uint32_t index);
void mathBitClear(uint8_t* bits, uint32_t index);
uint32_t mathBitTest(const uint8_t* bits, uint32_t index);

}  // namespace detip::native::math

#pragma once

// ml_colour_b1, native: colours, blended as packed RGBA dwords.

#include <cstdint>

namespace detip::native::ml {

uint32_t mlColourBlendPacked(uint32_t a, uint32_t b, float t);

}  // namespace detip::native::ml

#pragma once

// ml_colour, native: colours, between a float4 (r, g, b, a in 0..1) and a packed RGBA dword.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

uint8_t* mlColourPackFromV4(uint8_t* out, const float* colour);
void mlColourUnpackToV4(uint32_t colour, mlVec4* out);

}  // namespace detip::native::ml

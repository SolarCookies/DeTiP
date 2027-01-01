#pragma once

// anim, native: the bitstream codecs' workspace and key range functions (stage 1 anim/anim_bitstream.cpp). Each is
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "lib/anim/anim_types.h"

namespace detip::native::anim {

uint32_t animBitstreamGetBufferSize(const timeVaryingData* tvd);
void animBitstreamInitBuffer(uint8_t* buffer, const timeVaryingData* tvd);
void animKeyRangeSample(const uint32_t* range, float t, float scale, float offset, float* out);

}  // namespace detip::native::anim

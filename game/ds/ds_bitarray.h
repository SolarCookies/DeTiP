#pragma once

// ds_bitarray, native: arrays of bits whose bytes follow the header. Its serialiser is in ds_serialise.h.

#include <cstdint>

#include "game/ds/ds_types.h"

namespace detip::native::ds {

dsBitArray_s* dsBitArrayAlloc(uint32_t numberOfBits);
uint32_t dsBitArrayCountBits(const dsBitArray_s* array);

}  // namespace detip::native::ds

// ds_bitarray, native: arrays of bits whose bytes follow the header.

#include "game/ds/ds_bitarray.h"

#include <bit>

#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::ds {

// dsBitArrayAlloc(numberOfBits): a new cleared bit array, its bytes padded to whole words, or null when out of memory.
dsBitArray_s* dsBitArrayAlloc(uint32_t numberOfBits) {
  const uint32_t bytes = (numberOfBits + 7) >> 3;
  const uint32_t padding = (bytes - 1) & 3;
  uint8_t* const block = static_cast<uint8_t*>(gl::glMemAllocCleared(bytes - padding + 3 + static_cast<uint32_t>(sizeof(dsBitArray_s))));
  dsBitArray_s* const array = reinterpret_cast<dsBitArray_s*>(block);
  if (array != nullptr) {
    array->numberOfBits = numberOfBits;
    array->numberOfBytes = bytes;
    array->base = block + sizeof(dsBitArray_s);
  }
  return array;
}
DETIP_NATIVE(sub_8220A860, dsBitArrayAlloc);

// dsBitArrayCountBits(array): the number of bits set (proposed name).
// Stage 1 not verified yet.
uint32_t dsBitArrayCountBits(const dsBitArray_s* array) {
  uint32_t count = 0;
  const uint8_t* const base = array->base;
  const uint8_t* const end = base + array->numberOfBytes;
  for (const uint8_t* byte = base; byte < end; ++byte) {
    count += static_cast<uint32_t>(std::popcount(*byte));
  }
  return count;
}
DETIP_NATIVE(sub_8220A8C8, dsBitArrayCountBits);

}  // namespace detip::native::ds

#pragma once

// math_keys, native: the bitstream codec's frame cache decoders (stage 1 math/math_keys.cpp): the packed key channels
// the math library decodes into the cache's four lines. Each is marked with its guest symbol where it is defined. The
// structures are the bitstream codec's (lib/bitstream/bitstream_types.h; math_keys.cpp's names for them are noted
// there).

#include <cstdint>

#include "lib/bitstream/bitstream_types.h"

namespace detip::native::math {

void mathOptionsSetWord100(bitstream::BitstreamDecompressor* options, bitstream::BitstreamCache* value);
void mathKeysDecodeGroup(const bitstream::BitstreamHeader* set, const uint8_t** values, const uint8_t** indices, uint8_t** index_out, const bitstream::BitstreamCache* decoder, uint8_t flags, uint32_t* key, uint32_t channel, uint32_t column, float* const* outputs, uint8_t* index_half);
uint32_t mathKeysCountIndices(const bitstream::BitstreamHeader* set);
void ComputeInterpBits(uint32_t frames, bitstream::BitstreamCache* cache, uint32_t keyBytes, uint32_t interpBitBytes, const bitstream::BitstreamHeader* header);
void DecompressFrameLo(const bitstream::BitstreamHeader* header, bitstream::BitstreamDecompressor* dec, const uint8_t* bits, float* out);
void CacheFetch(const bitstream::BitstreamHeader* header, bitstream::BitstreamDecompressor* dec, const uint32_t* keys, uint32_t mask);

}  // namespace detip::native::math

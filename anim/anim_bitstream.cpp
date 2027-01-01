// anim_bitstream, native: the bitstream codecs' workspace (a frame cache, lib/bitstream) and the linear key sample of
// their dequantisation tables.

#include <cstdint>

#include "anim/anim_bitstream.h"
#include "core/native.h"
#include "lib/bitstream/bitstream.h"

#pragma clang fp contract(off)

namespace detip::native::anim {

namespace {

const bitstream::BitstreamHeader* HeaderOf(const timeVaryingData* tvd) {
  return static_cast<const bitstream::BitstreamHeader*>(tvd->data.get());
}

}  // namespace

// animBitstreamGetBufferSize(tvd): the bytes a frame cache for tvd's stream needs, or 0 without a header.
uint32_t animBitstreamGetBufferSize(const timeVaryingData* tvd) {
  const bitstream::BitstreamHeader* const header = HeaderOf(tvd);
  if (header == nullptr) {
    return 0;
  }
  return bitstream::bitstreamGetCacheSize(header);
}
DETIP_NATIVE(sub_82929160, animBitstreamGetBufferSize);

// animBitstreamInitBuffer(buffer, tvd): lays buffer out as a frame cache of quaternion records for tvd's stream.
// Nothing happens without a header or a buffer.
void animBitstreamInitBuffer(uint8_t* buffer, const timeVaryingData* tvd) {
  const bitstream::BitstreamHeader* const header = HeaderOf(tvd);
  if (header == nullptr || buffer == nullptr) {
    return;
  }
  bitstream::bitstreamInitCache(reinterpret_cast<bitstream::BitstreamCache*>(buffer), header, 1);
}
DETIP_NATIVE(sub_82929198, animBitstreamInitBuffer);

// animKeyRangeSample(range, t, scale, offset, out): (min + (max - min) * t + offset) * scale, from the unsigned values of
// range's frames 1 and 2 (min and max) as floats.
void animKeyRangeSample(const uint32_t* range, float t, float scale, float offset, float* out) {
  const float max = static_cast<float>(range[2]);
  const float min = static_cast<float>(range[1]);
  *out = (min + (max - min) * t + offset) * scale;
}
DETIP_NATIVE(sub_82929378, animKeyRangeSample);

}  // namespace detip::native::anim

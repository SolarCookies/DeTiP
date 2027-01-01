// ml_spline_segment, native: finding the segment of a key table a spline parameter falls in.

#include "ml/ml_spline_segment.h"

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

// divwu as the original does it: a division by zero gives 0.
uint32_t DivideOrZero(uint32_t value, uint32_t divisor) {
  return divisor != 0 ? value / divisor : 0;
}

// value modulo count, by divwu, mullw and subf: value itself when count is 0.
uint32_t Wrap(uint32_t value, uint32_t count) {
  return value - DivideOrZero(value, count) * count;
}

// The key a scaled parameter falls on: fctidz, of which the original keeps the low 16 bits.
uint32_t KeyIndex(float scaled) {
  return static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(scaled));
}

}  // namespace

// mlSplineGetSegment(count, t, prev, segment, next, after, looped): the four keys around t (0..1) along a table of
// count keys, and t within that segment. A looped table has count segments and wraps every index; an open one has
// count - 1 and clamps prev and after to its ends. Returns t * segments less the segment index, where that index is
// read back from segment after all four stores (segment may be one of the others). A looped table of 0 keys traps in
// the original (a logged warning) and then divides by zero, which gives 0.
float mlSplineGetSegment(uint32_t count, float t, uint16_t* prev, uint16_t* segment, uint16_t* next, uint16_t* after, int32_t looped) {
  float scaled;
  if (looped != 0) {
    scaled = static_cast<float>(count) * t;
    const uint32_t index = Wrap(KeyIndex(scaled), count);
    *segment = static_cast<uint16_t>(index);
    *next = static_cast<uint16_t>(Wrap(index + 1, count));
    *after = static_cast<uint16_t>(Wrap(index + 2, count));
    *prev = static_cast<uint16_t>(Wrap(index + count - 1, count));
  } else {
    const uint32_t last = count - 1;
    scaled = static_cast<float>(last) * t;
    const uint32_t index = KeyIndex(scaled);
    *segment = static_cast<uint16_t>(index);
    *prev = static_cast<uint16_t>(index - (index != 0 ? 1 : 0));
    const uint32_t next_index = index + (index != last ? 1 : 0);
    *next = static_cast<uint16_t>(next_index);
    *after = static_cast<uint16_t>(next_index + ((next_index & 0xFFFF) != last ? 1 : 0));
  }
  return scaled - static_cast<float>(*segment);
}
DETIP_NATIVE(sub_8224A8D8, mlSplineGetSegment);

}  // namespace detip::native::ml

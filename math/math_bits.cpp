// math_bits, native: bit arrays, the most significant bit of each byte first.

#include "math/math_bits.h"

#include "core/native.h"

namespace detip::native::math {

namespace {

// 0x82B94B44: the mask of each bit in its byte.
constexpr uint8_t kBitMask[8] = {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01};

}  // namespace

// mathBitSet(bits, index): sets bit index of the array.
void mathBitSet(uint8_t* bits, uint32_t index) {
  bits[index >> 3] |= kBitMask[index & 7];
}
DETIP_NATIVE(sub_8292B9D8, mathBitSet);

// mathBitClear(bits, index): clears bit index of the array.
void mathBitClear(uint8_t* bits, uint32_t index) {
  bits[index >> 3] &= static_cast<uint8_t>(~(0x80u >> (index & 7)));
}
DETIP_NATIVE(sub_8292BA00, mathBitClear);

// mathBitTest(bits, index): the mask of bit index in its byte when it is set, else 0.
uint32_t mathBitTest(const uint8_t* bits, uint32_t index) {
  return kBitMask[index & 7] & bits[index >> 3];
}
DETIP_NATIVE(sub_8292BA20, mathBitTest);

}  // namespace detip::native::math

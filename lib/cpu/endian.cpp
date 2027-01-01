// endian, native: swapping the byte order of a 2, 4 or 8 byte value in place.

#include "lib/cpu/endian.h"

#include "core/native.h"

namespace detip::native::cpu {

// cpuSwapEndian(data, size): reverses the bytes of the value at data for a size of 2, 4 or 8; any other size changes
// nothing.
void cpuSwapEndian(void* data, uint32_t size) {
  uint8_t* const bytes = static_cast<uint8_t*>(data);
  switch (size) {
    case 2:
    case 4:
    case 8:
      for (uint32_t i = 0; i < size / 2; ++i) {
        const uint8_t low = bytes[i];
        bytes[i] = bytes[size - 1 - i];
        bytes[size - 1 - i] = low;
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82933F08, cpuSwapEndian);

}  // namespace detip::native::cpu

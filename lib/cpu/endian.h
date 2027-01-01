#pragma once

// endian, native: swapping the byte order of a 2, 4 or 8 byte value in place.

#include <cstdint>

namespace detip::native::cpu {

void cpuSwapEndian(void* data, uint32_t size);

}  // namespace detip::native::cpu

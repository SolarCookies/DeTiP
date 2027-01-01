// bspatch, native: the patch format's numbers, and operator new, which the source map files here.

#include <new>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/bsdiffwrapper/bsdiffwrapper.h"

namespace detip::native::bsdiff {

// offtin(buf): a 32 bit number stored little endian as a magnitude, its top bit the sign.
int32_t offtin(const uint8_t* buf) {
  uint32_t y = buf[3] & 0x7Fu;
  for (int i = 2; i >= 0; --i) {
    y = (y << 8) + buf[i];
  }
  return (buf[3] & 0x80u) != 0 ? -static_cast<int32_t>(y) : static_cast<int32_t>(y);
}
DETIP_NATIVE(sub_82ADE078, offtin);

}  // namespace detip::native::bsdiff

namespace detip::native::libcmt {

// operator new(size): the guest's malloc, retried while the new handler frees memory, and a bad_alloc thrown when it
// cannot. Natively the block comes from the native allocator, so a Ptr may hold it in 32 bit mode as well.
void* operator_new(uint32_t size) {
  for (;;) {
    void* memory = Allocate(size);
    if (memory != nullptr) {
      return memory;
    }
    const std::new_handler handler = std::get_new_handler();
    if (handler == nullptr) {
      break;
    }
    handler();
  }
  throw std::bad_alloc();
}
DETIP_NATIVE(sub_82ADE0B0, operator_new);

}  // namespace detip::native::libcmt

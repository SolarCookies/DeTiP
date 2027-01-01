// live_mem, native: the live code's memory (stage 1 game/live/live_mem.cpp), from the process heap on the guest and
// plain blocks natively.

#include <cstdlib>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/live/live.h"

namespace detip::native::live {

// liveMemAlloc(size): a block of size bytes from the process heap. RtlSizeHeap is asked for its size, which nobody
// reads; natively there is nothing to ask.
void* liveMemAlloc(uint32_t size) {
  return Allocate(size);
}
DETIP_NATIVE(sub_8222E5A0, liveMemAlloc);

// liveMemFree(block), inlined by the original: the block back to the process heap.
void liveMemFree(void* block) {
  Free(block);
}

}  // namespace detip::native::live

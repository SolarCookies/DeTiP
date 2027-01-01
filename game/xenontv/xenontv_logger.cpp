// xenontv_logger, native: the XTS logger's log entry, and the zlib inflate of a memory block the XTS code shares.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/thread/thread.h"
#include "game/xenontv/xenontv.h"
#include "lib/tntlibxe/zlib.h"

namespace detip::native::xenontv {

namespace {

// The lock around the shared inflate (0x83A561F4), free at start.
thread::threadSpinLock_s* ZlibLock() {
  static thread::threadSpinLock_s lock{-1};
  return &lock;
}

// The inflate's allocator (0x822A8988): every allocation is the one static buffer (0x83A561F8), and freeing does
// nothing (nullsub_1). A whole stream inflated in one call allocates only its state; a window would share the buffer
// with it, as on the guest. Natively the buffer is in the native arena, big enough for either.
void* ZlibAlloc([[maybe_unused]] void* opaque, [[maybe_unused]] uint32_t items, [[maybe_unused]] uint32_t size) {
  static void* const buffer = Allocate(std::max<size_t>(sizeof(zlib::inflate_state), size_t{1} << 15));
  return buffer;
}

void ZlibFree([[maybe_unused]] void* opaque, [[maybe_unused]] void* address) {
}

}  // namespace

// xenontvLogger::Log(self, unused, level, flags, text): the logger's own Log with the arguments moved down one.
uint32_t xenontvLogger__Log(xenontvLogger_s* self, [[maybe_unused]] uint32_t unused, uint32_t level, uint32_t flags, const char* text) {
  return self->vtable->log(self, level, flags, text);
}
DETIP_NATIVE(sub_822A88C0, xenontvLogger__Log);

// ZlibUncompressMemory(source, sourceSize, dest, destSize): source inflated into dest (*destSize bytes of room, the bytes
// written on return) in one call, under the zlib lock; inflateEnd's result.
int32_t ZlibUncompressMemory(const void* source, uint32_t sourceSize, void* dest, uint32_t* destSize) {
  thread::threadSpinLockLock(ZlibLock());
  zlib::z_stream stream{};
  stream.next_in = static_cast<uint8_t*>(const_cast<void*>(source));
  stream.avail_in = sourceSize;
  stream.next_out = static_cast<uint8_t*>(dest);
  stream.zalloc = ZlibAlloc;
  stream.zfree = ZlibFree;
  stream.opaque = nullptr;
  stream.avail_out = *destSize;
  zlib::inflateInit_(&stream, zlib::kZlibVersion, static_cast<int32_t>(sizeof(zlib::z_stream)));
  zlib::inflate(&stream, zlib::Z_FINISH);
  const int32_t result = zlib::inflateEnd(&stream);
  *destSize = stream.total_out;
  thread::threadSpinLockUnlock(ZlibLock());
  return result;
}
DETIP_NATIVE(sub_822A88E8, ZlibUncompressMemory);

}  // namespace detip::native::xenontv

// debug_crash, native: the crash handler, the debug hooks, and a record search the linker placed beside them.

#include <chrono>
#include <thread>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/debug/debug.h"
#include "game/debug/debug_pending.h"
#include "game/fs/fs.h"

namespace detip::native::debug {

namespace {

// The crash handler's state (0x82C34FA4 on the guest).
struct CrashState {
  int32_t crashed;    // +0x04
  int32_t unknown_08; // +0x08
  int32_t handling;   // +0x0C set on the first exception
};

CrashState& Crash() {
  static CrashState state{};
  return state;
}

}  // namespace

Fn<debugHookFunc>* debugHookGetHooks() {
  static Fn<debugHookFunc>* const hooks = static_cast<Fn<debugHookFunc>*>(AllocateCleared(sizeof(Fn<debugHookFunc>) * kDebugHookCount));
  return hooks;
}

debugExceptionFilter* debugGetPreviousExceptionFilter() {
  static debugExceptionFilter filter = nullptr;
  return &filter;
}

// dbFindChunk(chunk, mask, type, id): the first record after chunk, in a chain of variable size records (a type byte,
// the byte offset to the next record, a 16 bit id, a 32 bit flag word), of the given type with a flag in mask and the
// given id (any id for -1). Returns it, or null at the end of the chain. (Proposed name: the code sits beside the crash
// handler but serves the db volume code.)
const db::dbModelVolume_s* dbFindChunk(const void* chunk, uint32_t mask, uint32_t type, uint32_t id) {
  struct Record {
    uint8_t type;
    uint8_t step;
    int16_t id;
    uint32_t flags;
  };
  const uint8_t* header = static_cast<const uint8_t*>(chunk);
  uint32_t step = reinterpret_cast<const Record*>(header)->step;
  if (step == 0) {
    return nullptr;
  }
  const uint8_t* record = header + step;
  while (record != nullptr) {
    const Record* fields = reinterpret_cast<const Record*>(record);
    if ((fields->flags & mask) != 0 && fields->type == (type & 0xFF)) {
      const int16_t wanted = static_cast<int16_t>(id);
      if (wanted == -1 || fields->id == wanted) {
        return reinterpret_cast<const db::dbModelVolume_s*>(record);
      }
    }
    step = fields->step;
    if (step == 0) {
      return nullptr;
    }
    record += step;
  }
  return nullptr;
}
DETIP_NATIVE(sub_82200728, dbFindChunk);

// meErrorHandler(exceptionPointers): the unhandled exception filter: file loads are aborted and the exception goes to
// the previous filter, once; a second exception waits here forever (the guest sleeps and spins 100 ms at a time).
// Retail also looks the exception's code up in its table of names (0x821187E0) and drops the result; that search has
// no effect and is left out.
int32_t meErrorHandler(void* exceptionPointers) {
  platform::GetLastError();
  fs::fsAbort();
  CrashState& state = Crash();
  if (state.handling != 0) {
    for (;;) {
      std::this_thread::yield();
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
  const debugExceptionFilter handler = *debugGetPreviousExceptionFilter();
  state.handling = 1;
  state.unknown_08 = 0;
  state.crashed = 1;
  return handler(exceptionPointers);
}
DETIP_NATIVE(sub_82200798, meErrorHandler);

// debugHookCall(id, scene): the debug hook id called with scene. Returns whether there was one.
int32_t debugHookCall(uint32_t id, void* scene) {
  const debugHookFunc hook = debugHookGetHooks()[id];
  if (hook == nullptr) {
    return 0;
  }
  hook(scene);
  return 1;
}
DETIP_NATIVE(sub_82200870, debugHookCall);

}  // namespace detip::native::debug

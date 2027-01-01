// DeTiP native: the function table behind Fn<P> in 32 bit pointer mode (native_ptr.h).
//
// A function pointer field of a struct that mirrors a guest layout has 4 bytes, as on the guest, so in 32 bit mode it
// holds an index into this table instead of the host function's address. A function gets its index the first time it
// is stored and keeps it; index 0 is null. Entries are never removed, so an index stays valid for the whole run.
// Storing takes a lock; reading an entry does not, as an index is only ever read after the store that made it.

#include "core/native_ptr.h"

#if DETIP_NATIVE_POINTER_BITS == 32

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <unordered_map>

namespace detip::native::detail {

namespace {

constexpr uint32_t kMaxFunctions = 1 << 16;

std::atomic<AnyFunction> g_functions[kMaxFunctions];

// The lock for storing and the index of every function stored, made on first use (and never destroyed, so a static
// object's destructor can still store a function at exit).
struct Registry {
  std::mutex mutex;
  std::unordered_map<AnyFunction, uint32_t> indices;
  uint32_t count = 1;
};

Registry& TheRegistry() {
  static Registry* const registry = new Registry;
  return *registry;
}

}  // namespace

uint32_t RegisterFunction(AnyFunction function) {
  if (function == nullptr) {
    return 0;
  }
  Registry& registry = TheRegistry();
  std::lock_guard lock(registry.mutex);
  const auto found = registry.indices.find(function);
  if (found != registry.indices.end()) {
    return found->second;
  }
  if (registry.count == kMaxFunctions) {
    std::fprintf(stderr, "detip native: the function table is full\n");
    std::abort();
  }
  const uint32_t index = registry.count++;
  g_functions[index].store(function, std::memory_order_release);
  registry.indices.emplace(function, index);
  return index;
}

AnyFunction RegisteredFunction(uint32_t index) {
  if (index >= kMaxFunctions) {
    std::fprintf(stderr, "detip native: function index %u is not in the function table\n", index);
    std::abort();
  }
  return g_functions[index].load(std::memory_order_acquire);
}

}  // namespace detip::native::detail

#endif

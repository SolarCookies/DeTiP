// Link stubs: the shared log and the pointer traps (stub_support.h).

#include "app/stubs/stub_support.h"

#include <atomic>
#include <cstdint>
#include <format>
#include <iterator>

#include "core/native_pointer_debug.h"
#include "platform/platform_crash.h"
#include "platform/platform_log.h"

namespace detip::native::app::stubs {

namespace {

// The stub that last logged on this thread: what TrapPointer names its slot after.
thread_local const char* t_lastHit = nullptr;

std::atomic<bool> g_traps = false;
std::atomic<uint32_t> g_trapSlots = 0;
// Each slot's stub, written once before its trap pointer is handed out.
std::atomic<const char*> g_trapNames[pointer_debug::kStubTrapSlots] = {};

// The crash report's note on an address in the trap range: the stub whose pointer it was used through.
bool NameTrap(uint64_t address, platform::CrashAddressNote& note) {
  uint32_t slot = 0;
  int64_t offset = 0;
  if (!pointer_debug::StubTrapSlotOf(address, &slot, &offset)) {
    return false;
  }
  const char* name = slot < g_trapSlots.load() ? g_trapNames[slot].load() : nullptr;
  const char sign = offset < 0 ? '-' : '+';
  const uint64_t distance = static_cast<uint64_t>(offset < 0 ? -offset : offset);
  const auto end = std::format_to_n(note.text, sizeof(note.text) - 1, "the pointer a link stub gave{}0x{:X}: {} is not native yet and its caller uses what it returns", sign, distance, name != nullptr ? name : "(a stub with no slot)");
  *end.out = 0;
  return true;
}

// A trap's first use when the program goes on after it (EnablePointerTraps with goOn).
void OnTrapUsed(uint32_t slot, uint64_t address, uint64_t instruction, bool write) {
  const char* name = slot < g_trapSlots.load() ? g_trapNames[slot].load() : nullptr;
  const int64_t offset = static_cast<int64_t>(address - reinterpret_cast<uint64_t>(pointer_debug::StubTrapPointer(slot)));
  char where[1024];
  platform::LogWarn("pointer traps: {} used: {} {}0x{:X} at {}; from now its pointer is zeroed memory", name != nullptr ? name : "(a stub with no slot)", write ? "writing" : "reading", offset < 0 ? "-" : "+", static_cast<uint64_t>(offset < 0 ? -offset : offset), platform::CodeAddressName(instruction, false, where, sizeof(where)));
}

}  // namespace

bool Hit(const char* name) {
  t_lastHit = name;
  platform::LogWarn("not native yet: {}", name);
  return true;
}

bool EnablePointerTraps(bool goOn) {
  if (!pointer_debug::ReserveStubTraps()) {
    return false;
  }
  if (goOn && !pointer_debug::ContinueAfterStubTraps(OnTrapUsed)) {
    platform::LogWarn("pointer traps: the fault handler that goes on after a trap could not be installed; a trap's use ends the program");
  }
  platform::CrashHandlerAddAddressNamer(NameTrap);
  g_traps.store(true);
  return true;
}

bool PointerTrapsEnabled() {
  return g_traps.load(std::memory_order_relaxed);
}

void* TrapPointer() {
  const char* const name = t_lastHit != nullptr ? t_lastHit : "(a stub that did not log first)";
  t_lastHit = nullptr;
  const uint32_t slot = g_trapSlots.fetch_add(1);
  if (slot >= pointer_debug::kStubTrapSlots) {
    platform::LogWarn("pointer traps: every slot is taken; {} shares one", name);
  } else {
    g_trapNames[slot].store(name);
  }
  void* const pointer = pointer_debug::StubTrapPointer(slot);
  platform::LogWarn("pointer traps: {} gives the trap pointer 0x{:016X}", name, reinterpret_cast<uint64_t>(pointer));
  return pointer;
}

}  // namespace detip::native::app::stubs

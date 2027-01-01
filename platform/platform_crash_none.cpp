// Crash reports where no backend is written yet (platform_crash.h): nothing is installed, and a crash ends the program
// as the system ends it. A backend is one file defining CrashHandlerInstall, chosen in CMakeLists.txt.

#include "platform/platform_crash.h"

#include <cstdint>
#include <cstdlib>
#include <format>

#include "platform/platform_log.h"

namespace detip::native::platform {

bool CrashHandlerInstall(const CrashOptions& options) {
  LogInfo("platform: no crash reports on this system yet");
  return false;
}

void CrashHandlerFrame() {}

void CrashHandlerTest() {
  LogInfo("platform: crashing on purpose to check the crash reports");
  static volatile uintptr_t address = 0x10;
  *reinterpret_cast<volatile uint32_t*>(address) = 0xDEAD;
  std::abort();
}

void CrashHandlerAddAddressNamer(CrashAddressNamer) {}

void CrashHandlerAddFlusher(CrashFlusher, void*) {}

std::string_view CodeAddressName(uint64_t address, bool, char* out, size_t capacity) {
  const auto result = std::format_to_n(out, static_cast<std::ptrdiff_t>(capacity - 1), "0x{:X}", address);
  *result.out = 0;
  return {out, static_cast<size_t>(result.out - out)};
}

}  // namespace detip::native::platform

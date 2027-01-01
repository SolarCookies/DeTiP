#pragma once

// quick_exit and at_quick_exit, which the Mac's C library has only since macOS 15: the program ended at once from any thread,
// with only the functions named for it run first and no static destructors behind the other threads' backs.

#include <cstdlib>

#if defined(__APPLE__)
#include <array>
#include <atomic>
#include <cstddef>
#endif

namespace detip::native {

#if defined(__APPLE__)

inline constexpr size_t kMaxAtQuickExit = 32;
inline std::array<void (*)(), kMaxAtQuickExit> gAtQuickExit{};
inline std::atomic<size_t> gAtQuickExitCount = 0;

inline void AtQuickExit(void (*function)()) {
  const size_t index = gAtQuickExitCount++;
  if (index < kMaxAtQuickExit) gAtQuickExit[index] = function;
}

[[noreturn]] inline void QuickExit(int code) {
  for (size_t left = gAtQuickExitCount.exchange(0); left > 0; --left) {
    if (left <= kMaxAtQuickExit && gAtQuickExit[left - 1]) gAtQuickExit[left - 1]();
  }
  std::_Exit(code);
}

#else

inline void AtQuickExit(void (*function)()) {
  ::at_quick_exit(function);
}

[[noreturn]] inline void QuickExit(int code) {
  ::quick_exit(code);
}

#endif

}  // namespace detip::native

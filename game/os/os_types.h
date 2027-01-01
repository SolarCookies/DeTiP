#pragma once

// os, native: the structures of stage 1 game/os/os_types.h: per thread stopwatches and the overhead they measure.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::os {

// One thread's timings in an osStopwatch, in performance counter ticks.
struct osStopwatchThread {
  int64_t total;           // +0x00
  uint32_t count;          // +0x08 laps
  uint8_t unknown_0C[4];   // +0x0C
  int64_t min;             // +0x10 -1 before the first lap
  int64_t max;             // +0x18
  int64_t start;           // +0x20
  int64_t last;            // +0x28
  uint8_t unknown_30[44];  // +0x30
  int32_t nesting;         // +0x5C starts not yet stopped
};
static_assert(sizeof(osStopwatchThread) == 0x60);

inline constexpr int kStopwatchThreads = 8;

// osStopwatch: a named stopwatch timing each thread on its own.
struct osStopwatch {
  Ptr<const char> name;                         // +0x00
  uint8_t unknown_04[4];                        // +0x04
  osStopwatchThread thread[kStopwatchThreads];  // +0x08
};

// osStopwatchWorkspace_s: what a stopwatch lap costs by itself (0x83DBCC78 on the guest).
struct osStopwatchWorkspace_s {
  int64_t overhead;  // +0x00
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(osStopwatch) == 0x308);
#endif

}  // namespace detip::native::os

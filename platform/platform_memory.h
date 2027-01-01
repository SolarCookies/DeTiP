#pragma once

// platform memory: what the program's process holds of the system's memory, for the asset service's figures
// (docs/native_assets.md 3.7 and 7). Never read by a game rule: the memory the PC has or the process holds must not
// change what the game does (docs/native_assets.md 4.2, D5).
//
// The system's available memory and its low memory signal (3.7) come here with the pressure stage (stage 4).

#include <cstdint>

namespace detip::native::platform {

struct ProcessMemory {
  uint64_t current = 0;  // the bytes of the process's memory in use now (its private commit on Windows), 0 when unknown
  uint64_t peak = 0;     // the most it has held since it started, 0 when unknown
};

// The process's memory now. Any thread.
ProcessMemory ProcessMemoryUse();

}  // namespace detip::native::platform

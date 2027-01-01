#pragma once

// platform hardware: what the PC the program runs on has, read once for the garden budget's default type of a new
// garden and its This PC row (docs/native_budget.md 4.5.1 and 12.1). Never read by a game rule: what the hardware is
// must not change what the game allows.

#include <cstdint>
#include <string>

namespace detip::native::platform {

struct Hardware {
  uint32_t memoryMiB = 0;     // the system memory
  uint32_t threads = 0;       // the logical processors
  uint32_t gpuVendor = 0;     // the first hardware graphics adapter's PCI vendor id (0x10DE NVIDIA, 0x1002 AMD, 0x8086 Intel), 0 unknown
  std::string gpuName;        // its name as the system gives it (UTF-8), empty when unknown
};

// The hardware, read on the first call.
const Hardware& HardwareProfile();

}  // namespace detip::native::platform

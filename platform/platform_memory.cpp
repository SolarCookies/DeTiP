// platform memory (platform_memory.h).

#include "platform/platform_memory.h"

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#elif defined(__linux__)
#include <cstdio>
#include <cstring>
#elif defined(__APPLE__)
#include <mach/mach.h>
#endif

namespace detip::native::platform {

#if defined(_WIN32)

ProcessMemory ProcessMemoryUse() {
  PROCESS_MEMORY_COUNTERS_EX counters = {};
  counters.cb = sizeof(counters);
  ProcessMemory memory;
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters))) {
    memory.current = counters.PrivateUsage;
    memory.peak = counters.PeakPagefileUsage;
  }
  return memory;
}

#elif defined(__linux__)

// From /proc/self/status: VmRSS and VmHWM, in kB.
ProcessMemory ProcessMemoryUse() {
  ProcessMemory memory;
  FILE* status = std::fopen("/proc/self/status", "r");
  if (status == nullptr) {
    return memory;
  }
  char line[256];
  while (std::fgets(line, sizeof(line), status) != nullptr) {
    unsigned long long kilobytes = 0;
    if (std::sscanf(line, "VmRSS: %llu kB", &kilobytes) == 1) {
      memory.current = kilobytes * 1024;
    } else if (std::sscanf(line, "VmHWM: %llu kB", &kilobytes) == 1) {
      memory.peak = kilobytes * 1024;
    }
  }
  std::fclose(status);
  return memory;
}

#elif defined(__APPLE__)

// The footprint, which is what the Mac's Activity Monitor shows.
ProcessMemory ProcessMemoryUse() {
  task_vm_info_data_t info = {};
  mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
  ProcessMemory memory;
  if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
    memory.current = info.phys_footprint;
    memory.peak = info.resident_size_peak;
  }
  return memory;
}

#else

ProcessMemory ProcessMemoryUse() {
  return {};
}

#endif

}  // namespace detip::native::platform

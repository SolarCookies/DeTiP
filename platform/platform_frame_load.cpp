// What the system did with the main thread during a frame (platform_frame_load.h).

#include "platform/platform_frame_load.h"

#include <chrono>
#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#include <windows.h>

#include <psapi.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#include <time.h>
#endif

#include "core/frame_stats.h"

namespace detip::native::platform {

namespace {

// Sums since the thread, the process and the PC started.
struct Load {
  std::chrono::nanoseconds work{};
  uint64_t pageFaults = 0;
  uint64_t pageReads = 0;
};

#if defined(_WIN32)

// The start of what NtQuerySystemInformation gives for SystemPerformanceInformation (2). The whole is longer, by how much
// differs between versions of Windows.
struct SystemPerformance {
  int64_t idleTime;
  int64_t readBytes;
  int64_t writeBytes;
  int64_t otherBytes;
  uint32_t reads;
  uint32_t writes;
  uint32_t others;
  uint32_t availablePages;
  uint32_t committedPages;
  uint32_t commitLimit;
  uint32_t peakCommitment;
  uint32_t pageFaults;
  uint32_t copiesOnWrite;
  uint32_t transitions;
  uint32_t cacheTransitions;
  uint32_t demandZeros;
  uint32_t pagesRead;
  uint32_t pageReads;
};
static_assert(offsetof(SystemPerformance, pageReads) == 84);

constexpr int kSystemPerformance = 2;
constexpr size_t kSystemPerformanceRoom = 1024;

using QuerySystem = LONG(NTAPI*)(int kind, void* data, ULONG size, ULONG* written);

uint64_t PageReads() {
  static const QuerySystem query = reinterpret_cast<QuerySystem>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation")));
  alignas(SystemPerformance) std::byte data[kSystemPerformanceRoom];
  return query != nullptr && query(kSystemPerformance, data, sizeof(data), nullptr) >= 0 ? reinterpret_cast<const SystemPerformance*>(data)->pageReads : 0;
}

std::chrono::nanoseconds TimeOf(const FILETIME& time) {
  return std::chrono::nanoseconds(((static_cast<int64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime) * 100);
}

Load LoadNow() {
  Load load;
  FILETIME created, ended, kernel, user;
  if (GetThreadTimes(GetCurrentThread(), &created, &ended, &kernel, &user)) {
    load.work = TimeOf(kernel) + TimeOf(user);
  }
  PROCESS_MEMORY_COUNTERS memory{};
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory))) {
    load.pageFaults = memory.PageFaultCount;
  }
  load.pageReads = PageReads();
  return load;
}

#elif defined(__unix__) || defined(__APPLE__)

// The page reads are the process's own here, which is what the PC's stand for on Windows.
Load LoadNow() {
  Load load;
  timespec time{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time) == 0) {
    load.work = std::chrono::seconds(time.tv_sec) + std::chrono::nanoseconds(time.tv_nsec);
  }
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage) == 0) {
    load.pageFaults = static_cast<uint64_t>(usage.ru_minflt + usage.ru_majflt);
    load.pageReads = static_cast<uint64_t>(usage.ru_majflt);
  }
  return load;
}

#else

Load LoadNow() {
  return {};
}

#endif

}  // namespace

void FrameLoadCount() {
  static Load last = LoadNow();
  const Load now = LoadNow();
  profile::FrameStatsAdd(profile::FrameStat::kMainWork, now.work - last.work);
  // The system's counters are 32 bits wide and may have gone round.
  profile::FrameStatsCount(profile::FrameCount::kPageFaults, static_cast<uint32_t>(now.pageFaults - last.pageFaults));
  profile::FrameStatsCount(profile::FrameCount::kPageReads, static_cast<uint32_t>(now.pageReads - last.pageReads));
  last = now;
}

}  // namespace detip::native::platform

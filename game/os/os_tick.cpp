// os_tick, native: time from the performance counter.

#include "core/native.h"
#include "game/os/os.h"
#include "game/os/os_pending.h"

namespace detip::native::os {

// osTickGetSecondsSinceTime(start): the seconds since the counter read *start, divided in double and rounded to float.
float osTickGetSecondsSinceTime(const int64_t* start) {
  const int64_t counter = static_cast<int64_t>(platform::QueryPerformanceCounter());
  const int64_t elapsed = static_cast<int64_t>(static_cast<uint64_t>(counter) - static_cast<uint64_t>(*start));
  const int64_t ticksPerSecond = platform::PerformanceFrequency();
  return static_cast<float>(static_cast<double>(elapsed) / static_cast<double>(ticksPerSecond));
}
DETIP_NATIVE(sub_82252808, osTickGetSecondsSinceTime);

}  // namespace detip::native::os

// os_stopwatch, native: per thread stopwatches over the performance counter, nested starts counting once.

#include "core/native.h"

#include <algorithm>
#include "core/native_alloc.h"
#include "game/os/os.h"
#include "game/os/os_pending.h"
#include "game/serialise/serialise.h"
#include "game/thread/thread.h"
#include "ml/ml_fpu.h"

namespace detip::native::os {

namespace {

constexpr double kPerOverheadLap = 0.001;  // 0x821614B8, one of the 1000 laps
constexpr int kOverheadLaps = 1000;

int64_t ReadCounter() {
  return static_cast<int64_t>(platform::QueryPerformanceCounter());
}

int64_t StartTicks() {
  return static_cast<int64_t>(platform::StartupPerformanceCounter());
}

// The empty name of osStopwatchCalculateOverhead's stopwatches (0x820A0E08), in the native arena so a Ptr may hold it.
const char* EmptyName() {
  static const char* const name = static_cast<const char*>(AllocateCleared(1));
  return name;
}

// A stopwatch built on the stack as its constructor does: named, every thread's timings cleared.
void InitStopwatch(osStopwatch* watch) {
  watch->name = EmptyName();
  for (osStopwatchThread& lap : watch->thread) {
    lap.total = 0;
    lap.count = 0;
    lap.min = -1;
    lap.max = 0;
    lap.start = 0;
    lap.nesting = 0;
    lap.last = 0;
  }
}

// A tick count as the original converts it: through a double and a float, back to an integer toward zero.
int64_t ThroughFloat(int64_t ticks) {
  return ml::fpu::ConvertToInt64TowardZero(static_cast<float>(static_cast<double>(ticks)));
}

}  // namespace

osStopwatchWorkspace_s* osStopwatchGetWorkspace() {
  static osStopwatchWorkspace_s workspace{};
  return &workspace;
}

// osStopwatchStart(watch): starts the running thread's lap; a start inside a started lap only nests.
void osStopwatchStart(osStopwatch* watch) {
  osStopwatchThread& lap = watch->thread[thread::threadCurrentId()];
  const int32_t nesting = lap.nesting + 1;
  lap.nesting = nesting;
  if (nesting == 1) {
    const int64_t now = ReadCounter();
    lap.start = static_cast<int64_t>(static_cast<uint64_t>(now) - static_cast<uint64_t>(StartTicks()));
  }
}
DETIP_NATIVE(sub_822525A0, osStopwatchStart);

// osStopwatchStop(watch): ends the running thread's lap at the outermost stop: its time (less the measured overhead, at
// least 0) is added to the total, the minimum and maximum, and the lap counted. A stop without a start does nothing.
void osStopwatchStop(osStopwatch* watch) {
  osStopwatchThread& lap = watch->thread[thread::threadCurrentId()];
  const int32_t nesting = lap.nesting;
  if (nesting == 0) {
    return;
  }
  lap.nesting = nesting - 1;
  if (nesting - 1 > 0) {
    return;
  }
  const int64_t now = ReadCounter();
  const uint64_t sinceStart = static_cast<uint64_t>(now) - static_cast<uint64_t>(lap.start) - static_cast<uint64_t>(StartTicks());
  int64_t elapsed = static_cast<int64_t>(sinceStart - static_cast<uint64_t>(osStopwatchGetWorkspace()->overhead));
  elapsed = std::max<int64_t>(elapsed, 0);
  lap.last = elapsed;
  lap.total = static_cast<int64_t>(static_cast<uint64_t>(lap.total) + static_cast<uint64_t>(elapsed));
  lap.max = std::max(lap.max, elapsed);
  const int64_t min = lap.min;
  if (elapsed < min || min == -1) {
    lap.min = elapsed;
  }
  ++lap.count;
}
DETIP_NATIVE(sub_82252620, osStopwatchStop);

// osStopwatchReset(watch): the running thread's timings cleared (its lap in progress, if any, carries on).
void osStopwatchReset(osStopwatch* watch) {
  osStopwatchThread& lap = watch->thread[thread::threadCurrentId()];
  lap.count = 0;
  lap.min = -1;
  lap.max = 0;
  lap.total = 0;
}
DETIP_NATIVE(sub_82252710, osStopwatchReset);

// osStopwatchCalculateOverhead(): measures what a stopwatch lap costs by itself. One watch times 1000 empty laps of a
// second one; its time, less one empty lap of its own (the cost of its own start and stop), divided by the laps, is the
// overhead osStopwatchStop takes off every lap.
void osStopwatchCalculateOverhead() {
  const uint32_t thread = thread::threadCurrentId();
  osStopwatch outer;
  osStopwatch inner;
  InitStopwatch(&outer);
  InitStopwatch(&inner);

  osStopwatchStart(&outer);
  osStopwatchStop(&outer);
  const int64_t bias = ThroughFloat(outer.thread[thread].total);
  osStopwatchReset(&outer);

  osStopwatchStart(&outer);
  for (int lap = 0; lap < kOverheadLaps; ++lap) {
    osStopwatchStart(&inner);
    osStopwatchStop(&inner);
  }
  osStopwatchStop(&outer);

  const int64_t outerTotal = outer.thread[thread].total;
  const int64_t innerTotal = inner.thread[thread].total;
  const uint64_t ticks = static_cast<uint64_t>(ThroughFloat(outerTotal)) - static_cast<uint64_t>(ThroughFloat(innerTotal)) - static_cast<uint64_t>(bias);
  const double lapTicks = static_cast<double>(ticks);
  osStopwatchGetWorkspace()->overhead = ml::fpu::ConvertToInt64TowardZero(lapTicks * kPerOverheadLap);
}
DETIP_NATIVE(sub_82252408, osStopwatchCalculateOverhead);

// osStopwatchWorkspace_Serialise(stream, workspace): the measured overhead. Returns 1.
int32_t osStopwatchWorkspace_Serialise(serialise::serialiseStream_s* stream, osStopwatchWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(osStopwatchWorkspace_s));
  serialise::RWInt64(stream, reinterpret_cast<uint64_t*>(&workspace->overhead), "overhead");
  return 1;
}
DETIP_NATIVE(sub_82252770, osStopwatchWorkspace_Serialise);

}  // namespace detip::native::os

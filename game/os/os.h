#pragma once

// os, native: per thread stopwatches and time from the performance counter (stage 1 game/os).

#include <cstdint>

#include "game/os/os_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::os {

// The stopwatch workspace (0x83DBCC78 on the guest).
osStopwatchWorkspace_s* osStopwatchGetWorkspace();

// os_stopwatch.cpp
void osStopwatchCalculateOverhead();
void osStopwatchStart(osStopwatch* watch);
void osStopwatchStop(osStopwatch* watch);
void osStopwatchReset(osStopwatch* watch);
int32_t osStopwatchWorkspace_Serialise(serialise::serialiseStream_s* stream, osStopwatchWorkspace_s* workspace);

// os_tick.cpp
float osTickGetSecondsSinceTime(const int64_t* start);

}  // namespace detip::native::os

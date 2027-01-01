#pragma once

// platform frame load, native only: what the system did with the main thread during a frame, for the frame statistics
// (core/frame_stats.h, docs/native_profiling.md 4). A long frame in which the thread hardly worked was spent waiting, and
// memory the system had put out to a disk is one thing a thread can wait for without calling anything.

namespace detip::native::platform {

// Adds what happened since the last call to the frame's row: the calling thread's processor time (FrameStat::kMainWork),
// the process's page faults (FrameCount::kPageFaults) and the reads the whole PC made from its disks to bring memory in
// (FrameCount::kPageReads). The main thread, once a frame, before FrameStatsFrameEnd.
void FrameLoadCount();

}  // namespace detip::native::platform

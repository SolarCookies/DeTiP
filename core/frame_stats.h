#pragma once

// Frame statistics, native only: a few top level timings of every frame of the main loop, in every build. They say in the
// log where a long frame went (FrameTimesText), and with the --frame-stats option (app/main.cpp, docs/native_profiling.md,
// docs/native_threading.md 8.3) every frame is written as one CSV row, so a hidden test run gives numbers without the
// profiler's viewer, and two builds replaying the same recording can be compared frame by frame. A section costs two
// readings of the clock.
//
// The sections are timed where they run, on any thread: slot 0's own (the pump, the tick, the draw and the waits in
// them) and the other threads' work that the main loop's frame leans on (slot 2's render jobs, the render thread's
// record and present). Each is the sum of its scopes' times since the last row; a section of another thread is counted
// in the row of the main loop frame during which it ended. Sections nest (the tick is inside the pre draw), so a row's
// sections do not add up to its frame. Counts (the A* searches and the nodes they expanded) are kept the same way.
//
// Timing never reaches the game: nothing here is read by the game's code.

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace detip::native::profile {

// The timed sections, in the CSV's column order.
enum class FrameStat : uint8_t {
  kPump,            // the frame's pump: the window's events, the frame's input and the imap turn (renderDevicePumpEvents)
  kImapTurn,        // the imap thread's turn at the frame's start, waited for (replayFramePump)
  kPreDraw,         // appMainTickPreDraw, the tick in it
  kFileTurn,        // the file thread's turns, waited for (fsTick)
  kTick,            // meTick: the scenes' ticks and post ticks
  kDraw,            // appMainDraw
  kJobWait,         // slot 0 waiting for slot 2's render jobs (the render manager's waits)
  kBeginFrameWait,  // slot 0 waiting for the renderer to free a frame (Renderer::BeginFrame)
  kPace,            // a hidden window's frame kept to 60 a second (asleep)
  kFrameEnd,        // replayFrameEnd: the fingerprint and a checkpoint when due
  kRenderJobs,      // slot 2 running render jobs (not its waiting)
  kRenderRecord,    // the render thread recording a frame for the GPU
  kRenderPresent,   // the render thread presenting
  kVisionTurn,      // the vision thread's turn at the frame's start, waited for (replayFramePump)
  kFiles,           // slot 0 in the system's file calls: opening, reading, asking for a file (FileTimeScope)
  kRenderFiles,     // the render thread in them, and waiting for a texture that is still being read
  kSystemEvents,    // slot 0 asking the system for the window's events (platform::PumpEvents)
  kControllers,     // slot 0 bringing the controllers up to date, the list of the devices included (platform::PumpEvents)
  kMainWork,        // slot 0's processor time in the frame; what is missing to the frame it waited (platform::FrameLoadCount)
  kCount,
};

// The counted events, after the sections in the CSV.
enum class FrameCount : uint8_t {
  kAStarSearches,  // A* searches run (aStarInstCalculatePath and the imap's own)
  kAStarNodes,     // nodes those searches expanded
  kFileCalls,      // slot 0's file calls (kFiles)
  kPageFaults,     // the process's page faults (platform::FrameLoadCount)
  kPageReads,      // reads of the whole PC from its disks to bring memory in, on Windows; the process's own elsewhere
  kDraws,          // draw calls recorded for the GPU (the SDL GPU backend's), those whose arguments a buffer holds as one
  kTriangles,      // the triangles they draw, without the ones a buffer holds the count of
  kShadowTriangles,      // of them in the sun and cube shadow passes
  kReflectionTriangles,  // of them in the water's reflection
  kOpaqueTriangles,      // of them in the opaque scene
  kCount,
};

// The GPU's time for a frame's work (render/frame/frame_core.h, GpuMark; docs/native_profiling.md 13), after the counts
// in the CSV: the whole frame, then what ends at each mark after the start (its uploads, compute, offscreen passes, the
// 16 passes, the overlay drawn into it, the present). A frame's GPU times are read once the GPU has finished it, as a
// later frame opens, and land in the row of the main loop frame during which they were read. Empty columns where the
// frame was not timed or the device has no timestamps.
inline constexpr size_t kFrameGpuColumns = 23;

namespace frame_stats_detail {

inline std::atomic<bool> gOn{false};
inline std::atomic<bool> gGpu{true};
inline std::array<std::atomic<uint64_t>, static_cast<size_t>(FrameStat::kCount)> gNanoseconds{};
inline std::array<std::atomic<uint64_t>, static_cast<size_t>(FrameCount::kCount)> gCounts{};
inline std::array<std::atomic<uint64_t>, kFrameGpuColumns> gGpuNanoseconds{};
inline std::atomic<bool> gGpuRead{false};
inline thread_local FrameStat tFileSection = FrameStat::kCount;  // where the thread's file calls go; kCount for nowhere
inline thread_local bool tInFileTime = false;                    // inside a FileTimeScope that counts

}  // namespace frame_stats_detail

// Whether --frame-stats is writing (the GPU is only timed then). Any thread.
inline bool FrameStatsOn() {
  return frame_stats_detail::gOn.load(std::memory_order_relaxed);
}

// Whether the frames' GPU work is timed pass by pass while --frame-stats writes. Each time ends the render pass it is taken
// after, which costs a tiled GPU (a phone's) the passes it would have joined: --frame-stats-gpu off measures without.
inline bool FrameStatsGpuOn() {
  return FrameStatsOn() && frame_stats_detail::gGpu.load(std::memory_order_relaxed);
}
inline void FrameStatsSetGpu(bool on) {
  frame_stats_detail::gGpu.store(on, std::memory_order_relaxed);
}

// Time spent in a section, added to the frame's row. Any thread.
inline void FrameStatsAdd(FrameStat stat, std::chrono::nanoseconds spent) {
  frame_stats_detail::gNanoseconds[static_cast<size_t>(stat)].fetch_add(static_cast<uint64_t>(spent.count()), std::memory_order_relaxed);
}

// Events counted into the frame's row. Any thread.
inline void FrameStatsCount(FrameCount count, uint64_t amount) {
  frame_stats_detail::gCounts[static_cast<size_t>(count)].fetch_add(amount, std::memory_order_relaxed);
}

// A frame's GPU times read back (kFrameGpuColumns of them, in milliseconds), added to the row. The render thread.
inline void FrameStatsAddGpu(const double* milliseconds, size_t count) {
  for (size_t i = 0; i < count && i < kFrameGpuColumns; ++i) {
    frame_stats_detail::gGpuNanoseconds[i].fetch_add(static_cast<uint64_t>(milliseconds[i] * 1e6), std::memory_order_relaxed);
  }
  frame_stats_detail::gGpuRead.store(true, std::memory_order_relaxed);
}

// Times its own life into a section.
class FrameStatScope {
 public:
  explicit FrameStatScope(FrameStat stat) : stat_(stat), start_(std::chrono::steady_clock::now()) {}
  ~FrameStatScope() { FrameStatsAdd(stat_, std::chrono::steady_clock::now() - start_); }
  FrameStatScope(const FrameStatScope&) = delete;
  FrameStatScope& operator=(const FrameStatScope&) = delete;

 private:
  FrameStat stat_;
  std::chrono::steady_clock::time_point start_;
};

// The section this thread's file calls go to: kFiles for the main thread, kRenderFiles for the render thread. A thread
// that never says so is not timed. Called by the thread itself, at its start.
inline void FileTimesInto(FrameStat stat) {
  frame_stats_detail::tFileSection = stat;
}

// Times the thread's calls for files (opening, reading, asking whether one is there) into its section, so the log can say
// when a frame waited for the disk. The platform's file calls (platform_files.h) have one already; code that opens files
// another way puts one around them. One inside another counts once.
class FileTimeScope {
 public:
  FileTimeScope() : counted_(!frame_stats_detail::tInFileTime && frame_stats_detail::tFileSection != FrameStat::kCount) {
    if (counted_) {
      frame_stats_detail::tInFileTime = true;
      start_ = std::chrono::steady_clock::now();
    }
  }
  ~FileTimeScope() {
    if (counted_) {
      frame_stats_detail::tInFileTime = false;
      FrameStatsAdd(frame_stats_detail::tFileSection, std::chrono::steady_clock::now() - start_);
      if (frame_stats_detail::tFileSection == FrameStat::kFiles) FrameStatsCount(FrameCount::kFileCalls, 1);
    }
  }
  FileTimeScope(const FileTimeScope&) = delete;
  FileTimeScope& operator=(const FileTimeScope&) = delete;

 private:
  bool counted_;
  std::chrono::steady_clock::time_point start_;
};

// One frame's times in milliseconds, and its counts.
struct FrameTimes {
  double frame = 0.0;  // wall time since the last frame's end; 0 for the first
  std::array<double, static_cast<size_t>(FrameStat::kCount)> sections{};
  std::array<uint64_t, static_cast<size_t>(FrameCount::kCount)> counts{};

  double Of(FrameStat stat) const { return sections[static_cast<size_t>(stat)]; }
  uint64_t Of(FrameCount count) const { return counts[static_cast<size_t>(count)]; }
};

// A frame this long is worth a line in the log.
inline constexpr double kLongFrameMs = 100.0;

// The CSV file opened and its header written; the rows start with the next frame end. False (and off) when the file
// cannot be made. The main thread, before the main loop.
bool FrameStatsOpen(const std::filesystem::path& file);
// The end of a main loop frame: its times given back and the sums cleared, and with the CSV open its row written (the
// frame's number, its wall time since the last frame end, each section and count). The main thread.
FrameTimes FrameStatsFrameEnd(uint64_t frame);
// Where a frame's time went, in words for the log: "322 ms: files 310 ms in 5 calls; events 0, tick 318, ...".
std::string FrameTimesText(const FrameTimes& times);
// The file closed. The main thread, after the main loop.
void FrameStatsClose();

}  // namespace detip::native::profile

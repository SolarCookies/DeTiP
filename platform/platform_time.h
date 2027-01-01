#pragma once

// Time: a monotonic tick in nanoseconds, and the rates the game's clock is built on.
//
// The game has no fixed step. It runs one update per rendered frame, written for the console's 30 frames a second, and
// measures each frame in 60 Hz retraces (its ticker clamps a frame to five of them). FrameTimer measures frames the same
// way for the main loop; the clamping and the scaling stay with the game's ticker.

#include <cstdint>

namespace detip::native::platform {

// Nanoseconds since some fixed point before the program started; never goes backwards.
using Ticks = uint64_t;

inline constexpr Ticks kTicksPerSecond = 1'000'000'000;

// The console's display refresh, the unit the game measures a frame in.
inline constexpr double kRetraceRate = 60.0;
// The frame rate the game was written for.
inline constexpr double kConsoleFrameRate = 30.0;

Ticks Now();

inline constexpr double TicksToSeconds(Ticks ticks) {
  return static_cast<double>(ticks) / static_cast<double>(kTicksPerSecond);
}

inline constexpr Ticks SecondsToTicks(double seconds) {
  return seconds <= 0.0 ? 0 : static_cast<Ticks>(seconds * static_cast<double>(kTicksPerSecond));
}

// How many 60 Hz retraces `seconds` spans, fractions kept.
inline constexpr double SecondsToRetraces(double seconds) {
  return seconds * kRetraceRate;
}

// Sleeps the calling thread for about `ticks`, more precisely than a plain sleep (it spins the last stretch).
void SleepPrecise(Ticks ticks);

// The game's clock: everything the game reads as the time comes from here (GameNow, and the console's performance
// counter, tick count and wall clock in platform_win32.h). Normally it is Now() and the host's wall clock.
//
// A recorded or replayed run (game/replay/replay.h) makes it virtual before the game starts: it starts at
// kGameClockStart, holds still while the boot and each frame run, and moves on only by GameClockAdvance, which the replay
// calls at each frame's start with the frame's length (measured while recording, read back on a replay). The wall clock
// is then the one the recording started at, moved on by the same steps, in the time zone it started in. So every run of
// a recording reads the same times wherever and whenever it runs.
Ticks GameNow();
inline constexpr Ticks kGameClockStart = kTicksPerSecond;
void GameClockMakeVirtual();
bool GameClockIsVirtual();
void GameClockAdvance(Ticks step);

// The wall clock: SDL's time (nanoseconds since 1970, UTC) and the host's local offset from UTC in seconds.
struct WallClock {
  int64_t utcNanoseconds = 0;
  int32_t utcOffsetSeconds = 0;
};
// The host's wall clock now.
WallClock HostWallClock();
// The virtual clock's wall clock at kGameClockStart (the recording's start).
void GameClockSetWall(const WallClock& wall);
// The wall clock the game reads now: the host's, or the virtual one moved on by the game clock.
WallClock GameWallClock();

// A wall clock's date and time in its own time zone.
struct LocalDateTime {
  int32_t year = 0;
  int32_t month = 0;
  int32_t day = 0;
  int32_t hour = 0;
  int32_t minute = 0;
  int32_t second = 0;
};
LocalDateTime WallClockLocal(const WallClock& wall);

// Measures the time between frames. Tick once at the start of every frame.
class FrameTimer {
 public:
  FrameTimer();

  // Starts a new frame and returns the seconds since the previous Tick (or since construction).
  double Tick();

  // The length of the last frame Tick measured.
  double FrameSeconds() const { return frameSeconds_; }
  double FrameRetraces() const { return SecondsToRetraces(frameSeconds_); }
  // Frames ticked so far.
  uint64_t FrameCount() const { return frameCount_; }

 private:
  Ticks last_ = 0;
  double frameSeconds_ = 0.0;
  uint64_t frameCount_ = 0;
};

}  // namespace detip::native::platform

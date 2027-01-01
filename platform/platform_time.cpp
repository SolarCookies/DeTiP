#include "platform/platform_time.h"

#include <atomic>

#include <SDL3/SDL_time.h>
#include <SDL3/SDL_timer.h>

namespace detip::native::platform {

namespace {

// The game clock (GameNow): virtual or not, and the virtual time and wall clock.
std::atomic<bool> gVirtual = false;
std::atomic<Ticks> gVirtualNow = kGameClockStart;
std::atomic<int64_t> gWallUtc = 0;
std::atomic<int32_t> gWallOffset = 0;

}  // namespace

Ticks Now() {
  return SDL_GetTicksNS();
}

void SleepPrecise(Ticks ticks) {
  if (ticks) SDL_DelayPrecise(ticks);
}

Ticks GameNow() {
  return gVirtual.load(std::memory_order_acquire) ? gVirtualNow.load(std::memory_order_acquire) : Now();
}

void GameClockMakeVirtual() {
  gVirtualNow.store(kGameClockStart, std::memory_order_release);
  gVirtual.store(true, std::memory_order_release);
}

bool GameClockIsVirtual() {
  return gVirtual.load(std::memory_order_acquire);
}

void GameClockAdvance(Ticks step) {
  gVirtualNow.fetch_add(step, std::memory_order_acq_rel);
}

WallClock HostWallClock() {
  WallClock wall;
  SDL_Time now = 0;
  if (!SDL_GetCurrentTime(&now)) return wall;
  wall.utcNanoseconds = now;
  SDL_DateTime local = {};
  if (SDL_TimeToDateTime(now, &local, true)) wall.utcOffsetSeconds = local.utc_offset;
  return wall;
}

void GameClockSetWall(const WallClock& wall) {
  gWallUtc.store(wall.utcNanoseconds, std::memory_order_release);
  gWallOffset.store(wall.utcOffsetSeconds, std::memory_order_release);
}

WallClock GameWallClock() {
  if (!GameClockIsVirtual()) return HostWallClock();
  WallClock wall;
  wall.utcNanoseconds = gWallUtc.load(std::memory_order_acquire) + static_cast<int64_t>(GameNow() - kGameClockStart);
  wall.utcOffsetSeconds = gWallOffset.load(std::memory_order_acquire);
  return wall;
}

LocalDateTime WallClockLocal(const WallClock& wall) {
  LocalDateTime local;
  SDL_DateTime time = {};
  if (!SDL_TimeToDateTime(wall.utcNanoseconds + static_cast<SDL_Time>(wall.utcOffsetSeconds) * 1'000'000'000, &time, false)) return local;
  local.year = time.year;
  local.month = time.month;
  local.day = time.day;
  local.hour = time.hour;
  local.minute = time.minute;
  local.second = time.second;
  return local;
}

FrameTimer::FrameTimer() : last_(Now()) {}

double FrameTimer::Tick() {
  const Ticks now = Now();
  frameSeconds_ = TicksToSeconds(now - last_);
  last_ = now;
  ++frameCount_;
  return frameSeconds_;
}

}  // namespace detip::native::platform

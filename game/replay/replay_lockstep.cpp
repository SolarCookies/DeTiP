// replay lockstep, native only (replay_lockstep.h).

#include "game/replay/replay_lockstep.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string_view>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "platform/platform_log.h"

namespace detip::native::replay {

namespace {

constexpr size_t kWorkers = static_cast<size_t>(LockstepWorker::kCount);
constexpr std::string_view kWorkerNames[kWorkers] = {"file", "imap", "vision"};
constexpr profile::FrameStat kWorkerStats[kWorkers] = {profile::FrameStat::kFileTurn, profile::FrameStat::kImapTurn, profile::FrameStat::kVisionTurn};

// How long the game's thread waits for a turn before it goes on without it: a worker stuck elsewhere would otherwise
// hang the game. Logged; the run is no longer in step then.
constexpr std::chrono::seconds kTurnTimeout{20};

// A worker's turns: given by the game's thread, taken and ended by the worker.
struct Turns {
  std::mutex mutex;
  std::condition_variable changed;
  uint64_t given = 0;
  uint64_t taken = 0;
  uint64_t ended = 0;
  bool timedOut = false;
};

std::atomic<bool> gOn = false;

Turns& TurnsOf(LockstepWorker worker) {
  static Turns turns[kWorkers];
  return turns[static_cast<size_t>(worker)];
}

}  // namespace

bool replayLockstepOn() {
  return gOn.load(std::memory_order_acquire);
}

void replayLockstepStart(const replayLockstepWake wakes[kWorkers]) {
  gOn.store(true, std::memory_order_release);
  for (size_t i = 0; i < kWorkers; ++i) {
    if (wakes[i] != nullptr) {
      wakes[i]();
    }
    replayLockstepRun(static_cast<LockstepWorker>(i));
  }
}

void replayLockstepRun(LockstepWorker worker) {
  if (!replayLockstepOn()) {
    return;
  }
  DETIP_ZONE("wait for lockstep turn");
  DETIP_ZONE_TEXT(kWorkerNames[static_cast<size_t>(worker)]);
  const profile::FrameStatScope stat(kWorkerStats[static_cast<size_t>(worker)]);
  Turns& turns = TurnsOf(worker);
  std::unique_lock lock(turns.mutex);
  const uint64_t turn = ++turns.given;
  turns.changed.notify_all();
  if (!turns.changed.wait_for(lock, kTurnTimeout, [&] { return turns.ended >= turn; }) && !turns.timedOut) {
    turns.timedOut = true;
    platform::LogError("replay: the {} thread took no turn for {} s; the game goes on without waiting for it, so this run is no longer in step", kWorkerNames[static_cast<size_t>(worker)], kTurnTimeout.count());
  }
}

void replayLockstepWaitTurn(LockstepWorker worker) {
  Turns& turns = TurnsOf(worker);
  std::unique_lock lock(turns.mutex);
  turns.changed.wait(lock, [&] { return turns.given > turns.taken; });
  turns.taken = turns.given;
}

void replayLockstepEndTurn(LockstepWorker worker) {
  Turns& turns = TurnsOf(worker);
  {
    std::lock_guard lock(turns.mutex);
    turns.ended = turns.taken;
  }
  turns.changed.notify_all();
}

}  // namespace detip::native::replay

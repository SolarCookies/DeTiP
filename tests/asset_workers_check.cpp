// DeTiP native: a self test of the asset workers (assets/asset_workers.h, docs/native_assets.md 3.8 and stage 5): the
// default count, work run off the calling thread, the classes served in order (wanted now, started, ahead), a queued aid
// moved up to a sooner class, one taken back off the queue before a worker starts it, and a stop dropping what is still
// queued.
//
// It prints every failed check and exits 1 when any failed.

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

#include "assets/asset_workers.h"
#include "platform/platform_thread.h"

namespace {

using namespace detip::native;
using namespace detip::native::assets;

int failures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

constexpr uint64_t kGate = 1;  // the first aid: its work waits until the test lets it go

std::mutex mutex;
std::vector<uint64_t> done;
std::thread::id workerThread;
platform::Event gateReached(platform::Event::Mode::kManual);
platform::Event gateOpen(platform::Event::Mode::kManual);
platform::Event allDone(platform::Event::Mode::kManual);
size_t expected = 0;

void Work(uint64_t aid) {
  if (aid == kGate) {
    gateReached.Set();
    gateOpen.Wait();
  }
  std::lock_guard lock(mutex);
  workerThread = std::this_thread::get_id();
  done.push_back(aid);
  if (done.size() == expected) {
    allDone.Set();
  }
}

}  // namespace

int main() {
  const uint32_t count = WorkersDefaultCount();
  Check(count >= 1 && count <= 6, "the default count is between 1 and 6");

  Check(!WorkersPush(5, WorkClass::kAhead), "nothing is queued with no workers");
  Check(!WorkersTake(5), "nothing is taken with no workers");

  // One worker, held on the first aid while the rest are queued, so the order they come out in is the queue's.
  expected = 6;
  WorkersStart(1, Work);
  Check(WorkersCount() == 1, "one worker started");
  Check(WorkersPush(kGate, WorkClass::kAhead), "the gate is queued");
  gateReached.Wait();
  Check(WorkersPush(10, WorkClass::kAhead), "an aid ahead is queued");
  Check(WorkersPush(11, WorkClass::kAhead), "a second aid ahead is queued");
  Check(WorkersPush(20, WorkClass::kStarted), "a started aid is queued");
  Check(WorkersPush(30, WorkClass::kWantedNow), "a wanted aid is queued");
  Check(WorkersPush(11, WorkClass::kWantedNow), "a queued aid is moved up");
  Check(WorkersPush(20, WorkClass::kAhead), "pushing a queued aid to a later class leaves it");
  Check(WorkersPush(12, WorkClass::kAhead), "a third aid ahead is queued");
  Check(WorkersTake(12), "a queued aid is taken back");
  Check(!WorkersTake(12), "an aid taken back is no longer queued");
  Check(WorkersPush(13, WorkClass::kAhead), "a fourth aid ahead is queued");
  gateOpen.Set();
  allDone.Wait();
  {
    std::lock_guard lock(mutex);
    const std::vector<uint64_t> order = {kGate, 30, 11, 20, 10, 13};
    Check(done == order, "the classes are served in order, each in the order queued");
    Check(workerThread != std::this_thread::get_id(), "the work runs on a worker, not the caller");
  }

  // A stop drops what is still queued: the worker is held again and the queued aid never runs.
  gateReached.Reset();
  gateOpen.Reset();
  expected = 100;
  Check(WorkersPush(kGate, WorkClass::kAhead), "the gate is queued again");
  gateReached.Wait();
  Check(WorkersPush(40, WorkClass::kAhead), "an aid is queued behind the gate");
  std::thread release([] {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    gateOpen.Set();
  });
  WorkersStop();
  release.join();
  Check(WorkersCount() == 0, "the workers are gone after the stop");
  {
    std::lock_guard lock(mutex);
    bool ranDropped = false;
    for (const uint64_t aid : done) {
      ranDropped |= aid == 40;
    }
    Check(!ranDropped, "an aid still queued at the stop never runs");
  }
  Check(!WorkersPush(41, WorkClass::kAhead), "nothing is queued after the stop");

  if (failures == 0) {
    std::printf("asset_workers_check: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}

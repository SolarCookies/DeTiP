// live_main_thread, native: the live thread (stage 1 game/live/live_main/live_main_thread.cpp), which ticks the sub
// processes that run off the main thread while the main thread lets it.

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/thread/thread.h"
#include "game/thread/thread_types.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kMsgThreadStart = 2;
constexpr uint32_t kMsgThreadStop = 3;
constexpr uint32_t kIdleSleep = 20;  // milliseconds, when no sub process wants a tick

// When a sub process asked to wait (in its tickThreadFn) and for how long.
struct ThreadWait {
  int64_t since;  // the performance counter then, 0 for no wait
  float seconds;
};

}  // namespace

// liveMainThreadSuperFunctionJobby(scene): the live thread's body: the postbox read, then the thread's ticks.
void liveMainThreadSuperFunctionJobby(void* data) {
  liveMainThreadMsgCheckPostbox(data);
  liveMainThreadTick();
}
DETIP_NATIVE(sub_8222DA70, liveMainThreadSuperFunctionJobby);

// liveMainThreadTick(): while the main thread lets it run, every sub process with a thread tick is ticked, except
// those still inside the wait they asked for; the thread sleeps 20ms when nothing was ticked. Depends on the clock.
int32_t liveMainThreadTick() {
  ThreadWait waits[kLiveMainSubProcesses] = {};
  const liveMainSubProcessesTable_s* table = liveMainGetSubProcesses();
  while (*liveMainGetThreadRunning() != 0) {
    uint32_t idle = 0;
    for (uint32_t i = 0; i < kLiveMainSubProcesses; ++i) {
      ThreadWait& wait = waits[i];
      const liveMainThreadFunc tickThreadFn = table[i].tickThreadFn;
      if (tickThreadFn == nullptr) {
        ++idle;
        continue;
      }
      if (wait.since > 0) {
        const int64_t now = static_cast<int64_t>(platform::QueryPerformanceCounter());
        const double frequency = static_cast<double>(platform::PerformanceFrequency());
        const float elapsed = static_cast<float>(static_cast<double>(now - wait.since) / frequency);
        if (!(elapsed > wait.seconds)) {
          ++idle;
          continue;
        }
        wait.seconds = 0.0f;
        wait.since = 0;
      }
      float asked = 0.0f;
      tickThreadFn(&asked);
      const float seconds = asked;
      if (seconds > 0.0f) {
        wait.seconds = seconds;
        wait.since = static_cast<int64_t>(platform::QueryPerformanceCounter());
      }
    }
    if (idle == kLiveMainSubProcesses) {
      platform::SleepMilliseconds(kIdleSleep);
    }
    liveMainThreadMsgCheckPostbox(nullptr);
  }
  return 0;
}
DETIP_NATIVE(sub_8222DA98, liveMainThreadTick);

// liveMainThreadMsgCheckPostbox(scene): the thread's mail read to the end: a start message lets the thread run, a
// stop message stops it.
void liveMainThreadMsgCheckPostbox(void* scene) {
  for (;;) {
    thread::threadMsg_s* msg = thread::threadMsgGetNextMail();
    if (msg == nullptr) {
      return;
    }
    const uint32_t id = msg->msgId;
    if (id == kMsgThreadStart) {
      *liveMainGetThreadRunning() = 1;
    } else if (id == kMsgThreadStop) {
      *liveMainGetThreadRunning() = 0;
    }
  }
}
DETIP_NATIVE(sub_8222DBD0, liveMainThreadMsgCheckPostbox);

}  // namespace detip::native::live

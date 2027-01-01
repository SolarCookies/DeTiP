// thread_main, native: the game's worker threads: starting them and waiting for them.

#include <chrono>
#include <thread>

#include "core/native.h"
#include "core/profile.h"
#include "game/debug/debug.h"
#include "game/fs/fs.h"
#include "game/replay/replay_lockstep.h"
#include "game/thread/thread.h"
#include "game/thread/thread_pending.h"
#include "platform/platform_thread.h"

namespace detip::native::thread {

namespace {

constexpr uint32_t kResumeSleep = 30;  // milliseconds
constexpr uint32_t kThreadStartHook = 14;  // a thread's start hook is hook 14 plus its id
constexpr uint32_t kThreadWakeHook = 20;   // its hook after each wake is hook 20 plus its id
constexpr uint32_t kVisionThread = 3;      // the vision camera's thread: the photo requests (vision_thread.cpp)
constexpr uint32_t kFileThread = 4;        // waits on the file system's event instead of a mailbox
constexpr uint32_t kImapThread = 5;        // the imap system's thread (imap_thread.cpp)
constexpr uint32_t kInfinite = 0xFFFFFFFFu;

// Each slot's thread name by its role, no longer than 15 characters (Linux's limit). No thread takes slot 6.
constexpr const char* kSlotNames[kThreadCount] = {"main", "live s1", "render jobs s2", "vision s3", "file s4", "imap s5", "slot 6", "boot movie s7"};

// Neither flag set: the thread has not started yet.
bool Waiting(const threadMainThread_s& thread) {
  return thread.started == 0 && thread.flag == 0;
}

void Sleep(uint32_t milliseconds) {
  if (milliseconds == 0) {
    std::this_thread::yield();
  } else {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
  }
}

}  // namespace

void threadMainSetCurrentSlot(uint32_t slot) {
  platform::SetCurrentThreadSlot(slot);
  if (slot < static_cast<uint32_t>(kThreadCount)) {
    platform::SetCurrentThreadName(kSlotNames[slot]);
  }
}

// threadMainResumeAllThreads(): every worker thread (all but the first) that has not started is resumed, 30 ms apart,
// then the loading screen is kept up until every thread has started.
void threadMainResumeAllThreads() {
  threadMainThread_s* threads = threadMainGetThreads();
  for (int i = 1; i < kMainThreadCount; ++i) {
    if (Waiting(threads[i])) {
      platform::ResumeThread(threads[i].handle);
      video::videoMainUpdateUILoadingScreen();
      Sleep(kResumeSleep);
    }
  }
  bool allStarted = false;
  do {
    allStarted = true;
    for (int i = 0; i < kMainThreadCount; ++i) {
      if (Waiting(threads[i])) {
        allStarted = false;
      }
    }
    video::videoMainUpdateUILoadingScreen();
    Sleep(0);
  } while (!allStarted);
}
DETIP_NATIVE(sub_8228D338, threadMainResumeAllThreads);

// threadMainInitThread(): run by each thread as it starts: its debug start hook, if any, called with null, and the
// thread marked started.
void threadMainInitThread() {
  const debug::debugHookFunc hook = debug::debugHookGetHooks()[threadCurrentId() + kThreadStartHook];
  if (hook != nullptr) {
    hook(nullptr);
  }
  threadMainGetThreads()[threadCurrentId()].started = 1;
}
DETIP_NATIVE(sub_8228D470, threadMainInitThread);

// meThreadStart(threadParameter): the entry of every game thread: its id (the parameter) made the thread's slot and the
// thread initialised. The main thread (0) returns 0; the file thread serves file opens and decompression on each wake,
// the others call their wake hook each time their mailbox's event fires. Neither returns.
//
// Native only: in a recorded or replayed run the file, imap and vision threads do that in turns the game's thread gives
// them (game/replay/replay_lockstep.h) rather than when their event fires, so their work lands on the same frames every
// run.
uint32_t meThreadStart(uint32_t threadParameter) {
  threadMainSetCurrentSlot(threadParameter);
  threadMainInitThread();
  const uint32_t thread = threadCurrentId();
  if (thread == 0) {
    return 0;
  }
  if (thread == kFileThread) {
    for (;;) {
      const bool lockstep = replay::replayLockstepOn();
      if (lockstep) {
        replay::replayLockstepWaitTurn(replay::LockstepWorker::kFile);
      } else {
        platform::HandleWait(fs::fsThreadAsyncGetWorkspace()->event, kInfinite);
      }
      {
        DETIP_ZONE("file thread work");
        fs::MeProcessFileOpenOperations();
        fs::MeProcessDecompressOperations();
      }
      if (lockstep) {
        replay::replayLockstepEndTurn(replay::LockstepWorker::kFile);
      }
    }
  }
  Fn<debug::debugHookFunc>* const hookSlot = &debug::debugHookGetHooks()[thread + kThreadWakeHook];
  const bool inStep = thread == kImapThread || thread == kVisionThread;
  const replay::LockstepWorker worker = thread == kImapThread ? replay::LockstepWorker::kImap : replay::LockstepWorker::kVision;
  for (;;) {
    const bool lockstep = inStep && replay::replayLockstepOn();
    if (lockstep) {
      replay::replayLockstepWaitTurn(worker);
    } else {
      const platform::Handle event = threadMsgGetWorkspace()->mailboxes[threadCurrentId()].event;
      platform::HandleWait(event, kInfinite);
    }
    if (const debug::debugHookFunc hook = *hookSlot) {
      DETIP_ZONE("game thread wake");
      hook(nullptr);
    }
    if (lockstep) {
      replay::replayLockstepEndTurn(worker);
    }
  }
}
DETIP_NATIVE(sub_8228D4E8, meThreadStart);

}  // namespace detip::native::thread

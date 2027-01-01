// imap_thread, native: the imap thread: it refreshes the influences of the maps the main thread hands it, until told to
// stop. The guest's critical section is the system's host recursive mutex, and its Sleep a host sleep.

#include <chrono>
#include <cstdint>
#include <mutex>
#include <thread>

#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/replay/replay_lockstep.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "core/profile.h"

namespace detip::native::imap {

namespace {

// threadMsgId_e
constexpr uint32_t kMsgImapList = 6;     // the payload an imapThreadListMsg_s
constexpr uint32_t kMsgImapStop = 7;
constexpr uint32_t kMsgImapStopped = 8;  // to the main thread
constexpr uint32_t kMainThread = 0;

constexpr std::chrono::milliseconds kIdleSleep{10};

void EnterCriticalSection(imapThread_s* workspace) {
  workspace->criticalSection->lock();
}

void LeaveCriticalSection(imapThread_s* workspace) {
  workspace->criticalSection->unlock();
}

}  // namespace

// The imap thread's workspace (the guest's imapThread_Me at 0x82BC0C34), made cleared on first use.
imapThread_s* imapThreadGetWorkspace() {
  static imapThread_s* const workspace = New<imapThread_s>();
  return workspace;
}

// imapThreadGetStopStatus, inlined by the original: nonzero once the imap thread is told to stop.
uint32_t imapThreadGetStopStatus() {
  return SharedLoad(imapThreadGetWorkspace()->stopStatus);
}

// imapThreadUpdateLoop(): refreshes the maps and reads the post until told to stop, sleeping 10 ms whenever no map
// needed it; once stopped, the main thread is told. Native only: in a recorded or replayed run each pass is one turn
// the game's thread gives the imap thread at a frame's start (game/replay/replay_lockstep.h), so the maps are refreshed
// on the same frames every run.
void imapThreadUpdateLoop() {
  imapThread_s* const workspace = imapThreadGetWorkspace();
  if (SharedLoad(workspace->stopStatus) != 0) {
    return;
  }
  do {
    const int32_t refreshed = meUpdateOutputImaps();
    imapThreadCheckPostbox(nullptr);
    if (SharedLoad(workspace->stopStatus) != 0) {
      thread::threadMsg_s* msg = nullptr;
      thread::threadMsgCreate(kMsgImapStopped, kMainThread, &msg);
      thread::threadMsgSend(msg);
    } else if (replay::replayLockstepOn()) {
      replay::replayLockstepEndTurn(replay::LockstepWorker::kImap);
      replay::replayLockstepWaitTurn(replay::LockstepWorker::kImap);
    } else if (refreshed != 0) {
      continue;
    } else {
      std::this_thread::sleep_for(kIdleSleep);
    }
  } while (SharedLoad(workspace->stopStatus) == 0);
}
DETIP_NATIVE(sub_824F6BB8, imapThreadUpdateLoop);

// meUpdateOutputImaps(): every handed over map whose items are up to date gets its influences refreshed by its policy
// (outside the critical section, the policy marked busy meanwhile) and its trapped test redone, then is marked as
// refreshed. Reads the post between maps and stops early when told to. Returns 1 when it refreshed any.
int32_t meUpdateOutputImaps() {
  DETIP_ZONE("meUpdateOutputImaps");
  imapThread_s* const workspace = imapThreadGetWorkspace();
  const imapThreadOutputMap_s* lastRefreshed = nullptr;
  EnterCriticalSection(workspace);
  const ds::dsList2_s* outputs = workspace->outputImaps;
  imapThreadOutput_s* const end = reinterpret_cast<imapThreadOutput_s*>(outputs->top.get());
  for (imapThreadOutput_s* block = reinterpret_cast<imapThreadOutput_s*>(outputs->base.get()); block < end; ++block) {
    if (SharedLoad(workspace->stopStatus) != 0) {
      break;
    }
    for (imapThreadOutputMap_s& output : block->maps) {
      imapThreadCheckPostbox(nullptr);
      if (SharedLoad(workspace->stopStatus) != 0) {
        break;
      }
      if (!output.inst || SharedLoad(output.data->processingState) != kDataItemsUpdated) {
        continue;
      }
      lastRefreshed = &output;
      imapUpdatePolicyInst_s* const policy = output.inst->policy;
      AtomicSwap(policy->processingState, kPolicyRefreshing);
      LeaveCriticalSection(workspace);
      const imapUpdatePolicyFunc_s* funcs = PolicyFuncs(policy);
      imapData_s* const data = output.data;
      funcs->updateMapInfluences(policy, data);
      imapDataUpdateTrapped(data);
      if (SharedLoad(data->processingState) == kDataItemsUpdated) {
        AtomicSwap(data->processingState, kDataInfluencesUpdated);
      }
      AtomicSwap(policy->processingState, kPolicyIdle);
      EnterCriticalSection(workspace);
    }
  }
  LeaveCriticalSection(workspace);
  return lastRefreshed != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_824F6C80, meUpdateOutputImaps);

// imapThreadCheckPostbox(scene): every message waiting for the imap thread read: a map list (with its critical section)
// replaces the thread's, a stop message stops it. After a new list the thread runs again (stop cleared, the update
// loop entered from here). The scene is not read.
void imapThreadCheckPostbox(app::appScene_s* scene) {
  imapThread_s* const workspace = imapThreadGetWorkspace();
  bool newList = false;
  for (thread::threadMsg_s* msg = thread::threadMsgGetNextMail(); msg != nullptr; msg = thread::threadMsgGetNextMail()) {
    const uint32_t msgId = thread::threadMsgGetId(msg);
    if (msgId == kMsgImapList) {
      newList = true;
      const imapThreadListMsg_s* payload = static_cast<const imapThreadListMsg_s*>(thread::threadMsgGetPayload(msg));
      workspace->criticalSection = payload->criticalSection;
      workspace->outputImaps = payload->outputImaps;
    } else if (msgId == kMsgImapStop) {
      std::atomic_ref<uint32_t>(workspace->stopStatus).store(1, std::memory_order_relaxed);
    }
  }
  if (newList) {
    std::atomic_ref<uint32_t>(workspace->stopStatus).store(0, std::memory_order_relaxed);
    imapThreadUpdateLoop();
  }
}
DETIP_NATIVE(sub_824F6DD8, imapThreadCheckPostbox);

}  // namespace detip::native::imap

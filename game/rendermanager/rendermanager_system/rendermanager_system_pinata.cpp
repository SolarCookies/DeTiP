// rendermanager_system_pinata, native: the game's side of the render manager: waiting for jobs, purging them when a
// scene or an avatar goes (through mail to the render thread), and the screen mask's occlusion queries. The player
// profile's wildcard list was linked into this object too and is serialised here.

#include <atomic>
#include <cstdint>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/draw/draw_device_pending.h"
#include "game/app/app_ticker.h"
#include "game/render/render_command_buffer.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_types.h"
#include "game/gl/gl_model_types.h"
#include "game/player/player_types.h"
#include "game/rendermanager/rendermanager.h"
#include "game/rendermanager/rendermanager_pending.h"
#include "game/rendermanager/rendermanager_wait.h"
#include "game/serialise/serialise.h"
#include "game/thread/thread.h"
#include "core/native.h"

namespace detip::native::rendermanager {

namespace {

// The render thread's mail.
constexpr uint32_t kMsgReset = 10;            // empty the ring and stop the loop
constexpr uint32_t kMsgPurgeScene = 14;       // drop the scene's jobs
constexpr uint32_t kMsgPurgeAvatar = 15;      // hold while an avatar goes
constexpr uint32_t kMsgFlushVisQueries = 17;  // the mask's queries are flushed
constexpr uint32_t kMsgJob = 12;              // a job for the render thread
constexpr uint32_t kMsgQueriesFenced = 16;    // the fence after the mask's queries passed: read them
constexpr uint32_t kRenderThread = 2;
constexpr uint32_t kRenderThreadId = 2;       // the render thread's flags

// A slot's job records are 3143 words apart; the mask manager's busy words a slot 274 words apart.
constexpr uint32_t kSlotBytes = 3143 * 4;
constexpr uint32_t kMaskSlotBytes = 274 * 4;

constexpr uint32_t kQueriesResetFence = 0xFFFF;
constexpr uint32_t kPausedFramesBeforeReset = 4;
constexpr uint32_t kVisibleSamples = 128;  // more samples than this and the item counts as visible

// The player profile's wildcards: 166 bools saved as a loop of one name.
constexpr uint32_t kWildcardCount = 166;

// A scene purge message's payload: the scene.
struct PurgeSceneMsg {
  Ptr<app::appScene_s> scene;
};

const rendermanagerJobRecords_s* Records(const scene::sceneRenderManagerWorkspace_s* manager, uint32_t slot) {
  return reinterpret_cast<const rendermanagerJobRecords_s*>(reinterpret_cast<const uint8_t*>(manager) + slot * kSlotBytes);
}

const rendermanagerScreenMaskManager_s* MaskSlot(const rendermanagerScreenMaskManager_s* manager, uint32_t slot) {
  return reinterpret_cast<const rendermanagerScreenMaskManager_s*>(reinterpret_cast<const uint8_t*>(manager) + slot * kMaskSlotBytes);
}

// The frames the queries stayed paused (0x83E9CE24).
int32_t& PausedFrames() {
  static int32_t frames = 0;
  return frames;
}

// A word a job's worker changes, as it is now.
uint32_t Peek(const uint32_t& word) { return std::atomic_ref<uint32_t>(const_cast<uint32_t&>(word)).load(std::memory_order_relaxed); }

}  // namespace

// rendermanagerSystemPinataWaitForJobToFinish(manager, unused, job): the game thread's mail handled until the job's
// busy word (the manager's word job + 4) is clear. Natively the thread sleeps between looks until mail comes
// (rendermanager_wait.h).
void rendermanagerSystemPinataWaitForJobToFinish(scene::sceneRenderManagerWorkspace_s* manager, [[maybe_unused]] uint32_t unused, uint32_t job) {
  DETIP_ZONE("wait for render job");
  const profile::FrameStatScope stat(profile::FrameStat::kJobWait);
  game::gameThreadMsgPinataCheckPostbox();
  const volatile uint32_t* busy = reinterpret_cast<const uint32_t*>(manager) + job + 4;
  while (*busy != 0) {
    thread::threadMsgWaitForMail(kJobWaitSleepMs);
    game::gameThreadMsgPinataCheckPostbox();
  }
}
DETIP_NATIVE(sub_82534278, rendermanagerSystemPinataWaitForJobToFinish);

// rendermanagerSystemPinataPurgeJobsOnSceneDestruct(scene): every job finished, the mask's queries flushed, then the
// render thread told to drop the scene's jobs and waited for (asleep, natively), and the device left idle.
void rendermanagerSystemPinataPurgeJobsOnSceneDestruct(app::appScene_s* scene) {
  rendermanagerSystemPinataWaitForAllJobsToFinish(scene::sceneGetScreenMaskManager(scene), app::appSceneGetRenderManager(scene), 0);
  rendermanagerSystemPinataFlushPendingVisQueries(scene::sceneGetScreenMaskManager(scene));
  rendermanagerSyncFlags_s* sync = rendermanagerGetSyncFlags();
  WaitWordSet(sync->busy, 1);
  std::atomic_thread_fence(std::memory_order_seq_cst);
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgPurgeScene, kRenderThread, &msg);
  static_cast<PurgeSceneMsg*>(thread::threadMsgGetPayload(msg))->scene = scene;
  thread::threadMsgSend(msg);
  WaitWordWhile(sync->busy, 1);
  std::atomic_thread_fence(std::memory_order_seq_cst);
  game::gameThreadMsgPinataCheckPostbox();
  render::renderDeviceBlockUntilIdle(render::renderGetDevice());
}
DETIP_NATIVE(sub_82534428, rendermanagerSystemPinataPurgeJobsOnSceneDestruct);

// Native only. The main loop ends with the last frame's jobs still on the render thread (they run a tick behind), and
// the program then shuts down the asset service and the device under them. The thread is sent the reset mail its
// postbox already handles, the same busy word handshake as a scene purge: it finishes the job in hand, empties its ring,
// sets its stop flag (so later job mail is dropped) and clears the word.
void rendermanagerSystemPinataStopRenderThread() {
  rendermanagerSyncFlags_s* sync = rendermanagerGetSyncFlags();
  if (sync->started == 0) {
    return;
  }
  WaitWordSet(sync->busy, 1);
  std::atomic_thread_fence(std::memory_order_seq_cst);
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgReset, kRenderThread, &msg);
  thread::threadMsgSend(msg);
  WaitWordWhile(sync->busy, 1);
  std::atomic_thread_fence(std::memory_order_seq_cst);
}

// rendermanagerSystemPinataPurgeJobsOnAvatarRemoval(scene, avatar): with a screen mask manager, every job finished, the
// render thread held, the avatar taken out of the render manager and its model out of the mask's queries, and the
// thread let go. Natively both threads sleep while they wait for each other's flag (rendermanager_wait.h).
void rendermanagerSystemPinataPurgeJobsOnAvatarRemoval(app::appScene_s* scene, avatar::avatarInst_s* avatar) {
  if (scene::sceneGetScreenMaskManager(scene) == nullptr) {
    return;
  }
  scene::sceneRenderManagerWorkspace_s* manager = app::appSceneGetRenderManager(scene);
  if (manager == nullptr) {
    return;
  }
  rendermanagerSystemPinataWaitForAllJobsToFinish(scene::sceneGetScreenMaskManager(scene), manager, 0);
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgPurgeAvatar, kRenderThread, &msg);
  thread::threadMsgSend(msg);
  rendermanagerThreadFlags_s* flags = rendermanagerGetThreadFlags(kRenderThreadId);
  WaitWordWhile(flags->holding, 0);
  game::gameThreadMsgPinataCheckPostbox();
  rendermanagerRemoveAvatar(manager, avatar);
  const model::modelInst_s* id = avatar->_model.draw;
  rendermanagerScreenMaskManager_s* mask = scene::sceneGetScreenMaskManager(scene);
  for (int32_t i = 0; i < mask->queryCount; ++i) {
    if (mask->queries[i] == id) {
      mask->queries[i] = nullptr;
    }
  }
  std::atomic_thread_fence(std::memory_order_seq_cst);
  WaitWordSet(flags->holding, 0);
  std::atomic_thread_fence(std::memory_order_acq_rel);
}
DETIP_NATIVE(sub_82534518, rendermanagerSystemPinataPurgeJobsOnAvatarRemoval);

// rendermanagerSystemPinataBeginDSVisQuery(manager, unused, item, device): while queries are paused, counts the frame
// (and after four resets the mask's queries); else the item's query begun (made first if it has none). Returns 1 when
// a query was begun.
int32_t rendermanagerSystemPinataBeginDSVisQuery(rendermanagerScreenMaskManager_s* manager, [[maybe_unused]] uint32_t unused, model::modelInst_s* item, gpu::D3DDevice* device) {
  int32_t& pausedFrames = PausedFrames();
  if (manager->queriesPaused != 0) {
    const int32_t frames = pausedFrames + 1;
    pausedFrames = frames;
    if (frames > static_cast<int32_t>(kPausedFramesBeforeReset)) {
      manager->queriesPaused = 0;
      manager->lastQueryFence = kQueriesResetFence;
      manager->queryCount = 0;
    }
    return 0;
  }
  const uint32_t query = item->visQuery;
  pausedFrames = 0;
  if (query == 0) {
    item->visQuery = render::renderDeviceCreateOcclusionQuery(device);
    return 0;
  }
  render::renderQueryBegin(query);
  return 1;
}
DETIP_NATIVE(sub_82534888, rendermanagerSystemPinataBeginDSVisQuery);

// rendermanagerSystemPinataEndDSVisQueryAndAddToList(manager, unused, item): the item's query ended and the item added
// to the mask's queries in flight.
void rendermanagerSystemPinataEndDSVisQueryAndAddToList(rendermanagerScreenMaskManager_s* manager, [[maybe_unused]] uint32_t unused, model::modelInst_s* item) {
  render::renderQueryEnd(item->visQuery);
  const int32_t count = manager->queryCount;
  manager->queries[count] = item;
  manager->queryCount = count + 1;
}
DETIP_NATIVE(sub_82534958, rendermanagerSystemPinataEndDSVisQueryAndAddToList);

// rendermanagerSystemPinataExecuteAndSpawn(scene) (the screen mask's, job 6; was screenMaskExecuteAndSpawn): 0 while
// the render thread is stopped, when the caller draws for itself. Else the mask job of the tick before waited for, its
// command buffer run into the frame when it was rendered, and after it, when the job asked, a fence; once that fence has
// passed the render thread is told to read the queries (mail 16). Then this tick's job is spawned. Natively the GPU's
// fences are not the game's to wait on, so the fence counts as passed at the next tick. The original waits through
// rendermanagerSystemPinataWaitForJobToFinish with the mask manager in its first argument (the mask's busy word of the
// parity); native code waits on that word itself.
uint32_t rendermanagerSystemPinataExecuteAndSpawn(app::appScene_s* scene) {
  if (rendermanagerGetSyncFlags()->synced != 0) {
    return 0;
  }
  rendermanagerScreenMaskManager_s* const mask = scene::sceneGetScreenMaskManager(scene);
  const uint32_t previous = (app::appGetTickCount() & 1) ^ 1;
  {
    DETIP_ZONE("wait for screen mask job");
    const profile::FrameStatScope stat(profile::FrameStat::kJobWait);
    game::gameThreadMsgPinataCheckPostbox();
    while (std::atomic_ref<uint32_t>(mask->busy[previous]).load(std::memory_order_acquire) != 0) {
      thread::threadMsgWaitForMail(kJobWaitSleepMs);
      game::gameThreadMsgPinataCheckPostbox();
    }
  }
  if (mask->rendered[previous] != 0 && mask->commandBuffers[previous] != 0) {
    render::renderCommandBufferRun(mask->commandBuffers[previous]);
    if (mask->fenceWanted[previous] != 0) {
      mask->lastQueryFence = 1;
      mask->queriesPaused = 1;
    } else if (mask->queriesPaused != 0) {
      mask->queriesPaused = 0;
      mask->lastQueryFence = kQueriesResetFence;
      thread::threadMsg_s* msg = nullptr;
      thread::threadMsgCreate(kMsgQueriesFenced, kRenderThread, &msg);
      thread::threadMsgSend(msg);
    }
  }
  rendermanagerSystemPinataRender(mask, &scene->renderManager, kJobScreenMask, scene, 0);
  return 1;
}
DETIP_NATIVE(sub_82534640, rendermanagerSystemPinataExecuteAndSpawn);

// rendermanagerSystemPinataRender(maskManager, manager, type, scene, slot): while the render thread runs, the mask's
// command buffers made when it has none, then, unless this tick's job is still busy, the job sent to the render thread
// (mail 12): marked busy with the tick it was spawned on, the render state captured into the mail (without the draw
// mode).
void rendermanagerSystemPinataRender(rendermanagerScreenMaskManager_s* maskManager, [[maybe_unused]] scene::sceneRenderManagerWorkspace_s* manager, uint32_t type, app::appScene_s* scene, uint32_t slot) {
  const uint32_t parity = app::appGetTickCount() & 1;
  if (rendermanagerGetSyncFlags()->started == 0) {
    return;
  }
  for (uint32_t& buffer : maskManager->commandBuffers) {
    if (buffer == 0) {
      buffer = render::renderCommandBufferCreate();
    }
  }
  if (maskManager->busy[parity] != 0) {
    return;
  }
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgJob, kRenderThread, &msg);
  rendermanagerJobMsg_s* job = static_cast<rendermanagerJobMsg_s*>(thread::threadMsgGetPayload(msg));
  job->parity = parity;
  job->parityCopy = parity;
  job->type = type;
  job->scene = scene;
  job->slot = slot;
  job->flags = 0;
  maskManager->busy[parity] = 1;
  maskManager->spawnTick[parity] = app::appGetTickCount();
  rendermanagerCaptureGlobalState(&job->state, parity, parity, scene, 0);
  thread::threadMsgSend(msg);
}
DETIP_NATIVE(sub_82534118, rendermanagerSystemPinataRender);

// playerProfileWildcard_Serialise(stream, wildcards): the profile's 166 wildcard flags read or written as one loop of
// bools (the structure's size set unless it already has one). Returns 1.
int32_t playerProfileWildcard_Serialise(serialise::serialiseStream_s* stream, player::playerProfileWildcards_s* wildcards) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(player::playerProfileWildcards_s));
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kWildcardCount; ++i) {
    RWBool(stream, &wildcards->flags[i], "fixedWildcardIds");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_82534068, playerProfileWildcard_Serialise);

// rendermanagerSystemPinataWaitForAllJobsToFinish(manager, jobs, slot): the game thread's mail handled until no job of
// the slot is busy: the six job types of both tick parities, and the screen mask manager's own.
void rendermanagerSystemPinataWaitForAllJobsToFinish(rendermanagerScreenMaskManager_s* manager, scene::sceneRenderManagerWorkspace_s* jobs, uint32_t flags) {
  DETIP_ZONE("wait for all render jobs");
  const profile::FrameStatScope stat(profile::FrameStat::kJobWait);
  uint32_t busy = 0;
  do {
    if (busy != 0) {
      thread::threadMsgWaitForMail(kJobWaitSleepMs);  // native only: asleep between looks (rendermanager_wait.h)
    }
    game::gameThreadMsgPinataCheckPostbox();
    busy = 0;
    for (uint32_t type = 0; type <= kJobTypes; ++type) {
      for (uint32_t parity = 0; parity < kTickParities; ++parity) {
        if (type == kJobScreenMask) {
          busy |= Peek(MaskSlot(manager, flags)->busy[parity]);
        } else {
          busy |= Peek(Records(jobs, flags)->types[type].busy[parity]);
        }
      }
    }
  } while (busy != 0);
}
DETIP_NATIVE(sub_825342E0, rendermanagerSystemPinataWaitForAllJobsToFinish);

// rendermanagerSystemPinataFlushPendingVisQueries(manager): with queries paused, the GPU waited for up to the last
// query's fence, the queries reset, and the render thread told. (The original returns what SetEvent left, which no
// caller reads.)
void rendermanagerSystemPinataFlushPendingVisQueries(rendermanagerScreenMaskManager_s* manager) {
  if (manager->queriesPaused == 0) {
    return;
  }
  const uint32_t fence = manager->lastQueryFence;
  if (fence != 0) {
    render::renderDeviceBlockOnFence(render::renderGetDevice(), fence);
  }
  manager->queriesPaused = 0;
  manager->lastQueryFence = kQueriesResetFence;
  manager->queryCount = 0;
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgFlushVisQueries, kRenderThread, &msg);
  thread::threadMsgSend(msg);
}
DETIP_NATIVE(sub_825347B8, rendermanagerSystemPinataFlushPendingVisQueries);

// screenMaskReadOcclusionQueries(manager, list): every query of the list whose result is in read back: more than 128
// samples and its item is visible (counting the frames it stays so), else hidden for another 5 to 14 frames. The list
// is emptied.
void screenMaskReadOcclusionQueries(rendermanagerScreenMaskManager_s* manager, uint32_t list) {
  rendermanagerScreenMaskManager_s* queries = const_cast<rendermanagerScreenMaskManager_s*>(MaskSlot(manager, list));
  for (int32_t i = 0; i < queries->queryCount; ++i) {
    model::modelInst_s* entry = queries->queries[i];
    if (entry == nullptr) {
      continue;
    }
    uint32_t data[4] = {};
    if (render::renderQueryGetData(entry->visQuery, data, 0) != 0) {
      continue;
    }
    const uint32_t samples = data[3] - data[2];
    if (samples > kVisibleSamples) {
      entry->visQueryIsVisible = 1;
      entry->visQueryTimer = 0;
      ++entry->visQueryNumConsecutiveTestSuccesses;
    } else {
      entry->visQueryIsVisible = 0;
      const int32_t r = libcmt::rand();
      entry->visQueryTimer = r % 10 + 5;
      entry->visQueryNumConsecutiveTestSuccesses = 0;
    }
    queries->queries[i] = nullptr;
  }
  queries->queryCount = 0;
  std::atomic_thread_fence(std::memory_order_acq_rel);
}
DETIP_NATIVE(sub_825349B8, screenMaskReadOcclusionQueries);

}  // namespace detip::native::rendermanager

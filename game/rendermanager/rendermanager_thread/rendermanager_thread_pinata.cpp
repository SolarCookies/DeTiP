// rendermanager_thread_pinata, native: the render worker thread's side of the render manager. Each bounded thread owns
// a ring of 32 render jobs; the game thread posts them as mail (12), and the worker pops one at a time and runs its pass
// (the shadow buffer passes, the main pass's opaque and transparent halves, the light volumes with depth of field and
// fog, and the screen mask). Other mail restarts the ring, purges a scene's jobs, or holds the thread while an avatar
// goes.

#include <atomic>
#include <cstdint>
#include <cstring>

#include "game/app/app_access.h"
#include "game/gl/gl_model.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/rendermanager/rendermanager_pending.h"
#include "game/rendermanager/rendermanager_thread/rendermanager_thread_pinata.h"
#include "game/rendermanager/rendermanager_wait.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/thread/thread.h"
#include "core/native.h"
#include "core/profile.h"
#include "core/frame_stats.h"
#include "core/native_alloc.h"

namespace detip::native::rendermanager {

namespace {

// The render thread's mail.
constexpr uint32_t kMsgRestart = 9;
constexpr uint32_t kMsgReset = 10;
constexpr uint32_t kMsgJobDone = 11;
constexpr uint32_t kMsgJob = 12;
constexpr uint32_t kMsgPurgeScene = 14;
constexpr uint32_t kMsgPurgeAvatar = 15;
constexpr uint32_t kMsgFlushVisQueries = 16;
constexpr uint32_t kMsgIdle = 17;
constexpr uint32_t kGameThread = 0;
constexpr uint32_t kQueriesResetFence = 0xFFFF;

// The kinds of job.
enum JobKind : uint32_t {
  kDualShadow = 0,
  kCubeShadow = 1,
  kRegularShadow = 2,
  kMainOpaque = 3,
  kMainTransparent = 4,
  kLightVolumesDofFog = 5,
  kScreenMask = 6,
};

// A restart mail's and a scene purge mail's payloads: the frame, and the scene.
struct RestartMsg {
  uint32_t frame;
};
struct PurgeSceneMsg {
  Ptr<app::appScene_s> scene;
};

renderJobRing_s& Ring() {
  return *renderJobRingGet(thread::threadCurrentId());
}

rendermanagerThreadFlags_s& Flags() {
  return *rendermanagerGetThreadFlags(thread::threadCurrentId());
}

// A word another thread changes, read again each time.
int32_t Watch(const int32_t& word) {
  return std::atomic_ref<int32_t>(const_cast<int32_t&>(word)).load(std::memory_order_relaxed);
}

// The ring and the scene's mail state as a reset leaves them: idle, not flushed.
void SetRingIdle() {
  Ring().idle = 1;
  Ring().flushed = 0;
}

}  // namespace

rendermanagerSyncFlags_s* rendermanagerGetSyncFlags() {
  static rendermanagerSyncFlags_s flags;
  return &flags;
}

rendermanagerThreadFlags_s* rendermanagerGetThreadFlags(uint32_t thread) {
  static rendermanagerThreadFlags_s flags[thread::kThreadCount] = {};
  return &flags[thread];
}

// The job rings (0x83A61720 on the guest), each made cleared on its thread's first use.
renderJobRing_s* renderJobRingGet(uint32_t thread) {
  static Ptr<renderJobRing_s> rings[thread::kThreadCount] = {};
  if (rings[thread] == nullptr) {
    rings[thread] = static_cast<renderJobRing_s*>(AllocateCleared(sizeof(renderJobRing_s)));
  }
  return rings[thread];
}

// The jobs' recording devices: on the guest six device pointers a thread (0x82C4E788) and the screen mask's beside its
// ring. Natively game device records, whose one use is the command buffer they record into.
gpu::D3DDevice* rendermanagerGetJobDevice(uint32_t thread, uint32_t job) {
  static gpu::D3DDevice devices[thread::kThreadCount][kJobTypes + 1];
  return &devices[thread][job];
}

// rendermanagerThreadPinataMultithreadInit(data): a render thread as it starts: its recording devices ready, its stop
// and hold flags clear and its ring empty and idle.
void rendermanagerThreadPinataMultithreadInit([[maybe_unused]] void* data) {
  for (uint32_t job = 0; job <= kJobScreenMask; ++job) {
    *rendermanagerGetJobDevice(thread::threadCurrentId(), job) = {};
  }
  Flags().stop = 0;
  Flags().holding = 0;
  Ring().write = 0;
  Ring().read = 0;
  SetRingIdle();
}
DETIP_NATIVE(sub_82534B68, rendermanagerThreadPinataMultithreadInit);

// renderJobRingPop(): the running thread's next job, null when the ring is empty; jobs a purge dropped are passed over.
renderJob_s* renderJobRingPop() {
  renderJobRing_s& ring = Ring();
  while (ring.read != ring.write) {
    renderJob_s& job = ring.jobs[ring.read];
    ring.read = (ring.read + 1) % kRenderJobRingSize;
    if (job.inUse != 0) {
      return &job;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82535590, renderJobRingPop);

// renderWorkerThreadLoop(): the render worker's loop until told to stop: its mail handled, then the next job run (the
// thread's draw state marked invalid first) and, while the stop flag is set, the game thread told the job is done.
//
// Native only: with its ring and its mailbox empty the thread sleeps until mail comes (docs/native_threading.md 11.2);
// the original spun here on a hardware thread of its own, which on a PC is a whole core for the whole game. Every job
// and the stop come as mail, whose send wakes the thread, so the sleep misses neither.
void renderWorkerThreadLoop() {
  gl::glModelSetTargetDevice(nullptr);  // the model workspace's device of this thread slot (a thread local natively)
  while (Watch(Flags().stop) == 0) {
    rendermanagerThreadPinataCheckPostbox();
    renderJob_s* job = renderJobRingPop();
    if (job != nullptr) {
      DETIP_ZONE("render job");
      const profile::FrameStatScope stat(profile::FrameStat::kRenderJobs);
      scenegraph::scenegraphDrawGetWorkspace()->isStateValid = 0;
      switch (job->kind) {
        case kDualShadow:
          rendermanagerThreadCommonRenderDualShadowBufferingPass(job->manager, job->argA, job->argB, &job->data, job->argC);
          break;
        case kCubeShadow:
          rendermanagerThreadCommonRenderCubeShadowBufferingPass(job->manager, job->argA, job->argB, &job->data, job->argC);
          break;
        case kRegularShadow:
          rendermanagerThreadCommonRenderRegularShadowBufferingPass(job->manager, job->argA, job->argB, &job->data, job->argC);
          break;
        case kMainOpaque:
          rendermanagerThreadCommonRenderMainPassOpaque(job->manager, job->argA, job->argB, job->scene, &job->data, job->argC);
          break;
        case kMainTransparent:
          rendermanagerThreadCommonRenderMainPassTransparent(job->manager, job->argA, job->argB, job->scene, &job->data, job->argC);
          break;
        case kLightVolumesDofFog:
          renderJob5LightVolumesDofFog(job->manager, job->argA, job->argB, job->scene, &job->data, job->argC);
          break;
        case kScreenMask:
          renderJob6ScreenMask(job->maskManager, job->manager, job->argA, job->argB, job->scene, &job->data, job->argC);
          break;
        default:
          break;
      }
    }
    if (Watch(Flags().stop) != 0) {
      thread::threadMsg_s* msg = nullptr;
      thread::threadMsgCreate(kMsgJobDone, kGameThread, &msg);
      thread::threadMsgSend(msg);  // inlined by the original
    } else if (job == nullptr) {
      thread::threadMsgWaitForMail(thread::kWaitForMailForever);
    }
  }
}
DETIP_NATIVE(sub_82534C30, renderWorkerThreadLoop);

// rendermanagerThreadPinataCheckPostbox(): the render thread's mail handled until none is left. A restart (9) takes the
// frame and restarts the loop afterwards; a reset (10) empties the ring and stops the loop; a job (12) goes on the ring
// unless the loop is stopping; a scene purge (14) drops the scene's jobs and clears its mask manager and render lists;
// an avatar purge (15) holds until the game thread lets go; 16 and 17 mark the ring's mask queries flushed or the ring
// idle. (The game thread's flush sends 17.)
void rendermanagerThreadPinataCheckPostbox() {
  bool restart = false;
  rendermanagerSyncFlags_s* sync = rendermanagerGetSyncFlags();
  for (;;) {
    thread::threadMsg_s* msg = thread::threadMsgGetNextMail();
    if (msg == nullptr) {
      break;
    }
    void* payload = thread::threadMsgGetPayload(msg);
    switch (msg->msgId) {
      case kMsgRestart: {
        const uint32_t frameNumber = static_cast<const RestartMsg*>(payload)->frame;
        WaitWordSet(sync->busy, 0);
        restart = true;
        Ring().frame = frameNumber;
        std::atomic_thread_fence(std::memory_order_seq_cst);
        break;
      }
      case kMsgReset:
        Ring().read = 0;
        Ring().write = 0;
        Ring().idle = 1;
        Ring().flushed = 0;
        Flags().stop = 1;
        std::atomic_thread_fence(std::memory_order_acq_rel);
        WaitWordSet(sync->busy, 0);
        std::atomic_thread_fence(std::memory_order_seq_cst);
        break;
      case kMsgJob:
        if (Watch(Flags().stop) == 0) {
          const rendermanagerJobMsg_s* job = static_cast<const rendermanagerJobMsg_s*>(payload);
          renderJobRingPush(job->type, job->parity, job->parityCopy, &job->state, job->scene, job->slot);
        }
        break;
      case kMsgPurgeScene: {
        app::appScene_s* scene = static_cast<const PurgeSceneMsg*>(payload)->scene;
        for (renderJob_s& job : Ring().jobs) {
          if (job.scene == scene) {
            job.inUse = 0;
          }
        }
        rendermanagerScreenMaskManager_s* mask = scene::sceneGetScreenMaskManager(scene);
        for (uint32_t parity = 0; parity < kTickParities; ++parity) {
          mask->rendered[parity] = 0;
          mask->busy[parity] = 0;
          mask->spawnTick[parity] = 0;
          mask->fenceWanted[parity] = 0;
          mask->resultA[parity] = 0;
          mask->resultB[parity] = 0;
        }
        mask->queryCount = 0;
        mask->queriesPaused = 0;
        mask->lastQueryFence = kQueriesResetFence;
        rendermanagerClearLists(app::appSceneGetRenderManager(scene));
        SetRingIdle();
        WaitWordSet(sync->busy, 0);
        std::atomic_thread_fence(std::memory_order_seq_cst);
        break;
      }
      case kMsgPurgeAvatar:
        // Held asleep (natively; the original spun) until the game thread has taken the avatar out and lets go.
        WaitWordSet(Flags().holding, 1);
        std::atomic_thread_fence(std::memory_order_acq_rel);
        WaitWordWhile(Flags().holding, 1);
        break;
      case kMsgFlushVisQueries:
        if (Ring().idle == 0) {
          Ring().flushed = 1;
        }
        break;
      case kMsgIdle:
        SetRingIdle();
        break;
      default:
        break;
    }
  }
  if (restart) {
    Flags().stop = 0;
    std::atomic_thread_fence(std::memory_order_acq_rel);
    Flags().holding = 0;
    std::atomic_thread_fence(std::memory_order_acq_rel);
    renderWorkerThreadLoop();
  }
}
DETIP_NATIVE(sub_82534E70, rendermanagerThreadPinataCheckPostbox);

// renderJobRingPush(kind, a, b, data, scene, c): the job filled in at the ring's write position (marked in use, its pass
// data copied in, the scene's render manager and mask manager noted) and the write position moved on, wrapping at 32.
void renderJobRingPush(uint32_t kind, uint32_t argA, uint32_t argB, const rendermanagerGlobalState_s* data, app::appScene_s* scene, uint32_t argC) {
  renderJobRing_s& ring = Ring();
  renderJob_s& job = ring.jobs[ring.write];
  job.inUse = 1;
  job.kind = kind;
  job.argA = argA;
  job.argB = argB;
  job.scene = scene;
  job.argC = argC;
  job.data = *data;
  job.manager = app::appSceneGetRenderManager(scene);
  job.maskManager = scene::sceneGetScreenMaskManager(scene);
  ++ring.write;
  ring.write = static_cast<uint32_t>(static_cast<int32_t>(ring.write) % static_cast<int32_t>(kRenderJobRingSize));
}
DETIP_NATIVE(sub_82535460, renderJobRingPush);

}  // namespace detip::native::rendermanager

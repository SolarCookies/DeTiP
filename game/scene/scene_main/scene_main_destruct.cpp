// scene_main_destruct, native: tearing a scene down: the game's workspace, the scene's containers, pads, fx emitters,
// effects, weather, render targets, sounds and stream stacks, and the scene workspace itself.

#include <atomic>
#include <cstddef>
#include <cstring>
#include <mutex>

#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/fx/fx.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/thread/thread.h"
#include "game/scene/scene_types.h"
#include "game/weather/weather.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// A buffer freed and its pointer cleared, when there is one.
template <typename T>
void FreeAndClear(Ptr<T>& pointer) {
  if (pointer != nullptr) {
    gl::glMemFree(pointer.get());
    pointer = nullptr;
  }
}

// A render target released and its id cleared, when there is one.
void ReleaseAndClear(render::TextureId& target) {
  if (target) {
    render::Release(target);
    target = render::TextureId{};
  }
}

// A pool of fx emitters emptied and freed. Retail waits, going over the pool again and again, until no emitter is held.
void FreeEmitterPool(fx::fxNextGenEmitterGroup_s* pool) {
  bool busy;
  do {
    busy = false;
    for (int32_t i = 0; i < pool->count; ++i) {
      fx::fxNextGenEmitter_s* emitter = pool->slots.get()[i];
      if (emitter == nullptr) {
        continue;
      }
      if (emitter->held != 0) {
        busy = true;
        continue;
      }
      fx::fxNextGenEmitterFree(emitter);
      pool->slots.get()[i] = nullptr;
    }
  } while (busy);
  gl::glMemFree(pool->slots.get());
  gl::glMemFree(pool->sorted.get());
  gl::glMemFree(pool);
}

// The post process settings back to their defaults: no depth of field, no desaturation.
void ResetPostProcess() {
  post::postSettings_s* settings = post::postGetSettings();
  settings->unknown_14 = 0;
  settings->dof[1] = 0.0f;
  settings->dof[3] = 0.0f;
  settings->unknown_15 = 0;
  settings->dof[0] = 0.0f;
  settings->unknown_16 = 0;
  settings->dof[2] = 0.0f;
  settings->unknown_1C = 0;
  settings->unknown_10 = 0.0f;
  settings->unknown_18 = 1.0f;
  settings->unknown_20 = 0.0f;
  settings->unknown_24 = 1.0f;
  settings->unknown_28 = 1.0f;
  settings->unknown_2C = 0.0f;
  settings->unknown_30 = 0.0f;
  settings->unknown_44 = 0.0f;
  settings->unknown_48 = 0.0f;
}

// The objects of each effect list destroy themselves (their class's deleting destructor), each taking itself off.
void DestroyEffects(fx::effectNode_s* lists) {
  for (uint32_t i = 0; i < kSceneEffectLists; ++i) {
    fx::effectNode_s* head = &lists[i];
    for (fx::effectNode_s* link = head->next; link != nullptr; link = head->next) {
      fx::effectBase* effect = reinterpret_cast<fx::effectBase*>(reinterpret_cast<uint8_t*>(link) - offsetof(fx::effectBase, node));
      if (effect != nullptr) {
        effect->vtable->deletingDestructor(effect, 1);
      }
    }
  }
  gl::glMemFree(lists);
}

// The scene's playing one shot sounds stopped, unlinked and freed, under the list's lock.
void StopSounds(app::appScene_s* scene) {
  thread::threadSpinLock_s* lock = &scene->sfxOneShot.lock;
  thread::threadSpinLockLock(lock);
  ds::dsLinkedListNode_s* next = scene->sfxOneShot.sceneSfxOneShotListSentinel.nextPtr;
  while (next != nullptr) {
    ds::dsLinkedListNode_s* node = next;
    next = node->nextPtr;
    audio::audioCueStop(sceneSfxOneShotGetCue(reinterpret_cast<const sceneSfxOneShot_s*>(node)), 0);
    ds::dsLinkedListNode_s* previous = node->prevPtr;
    if (previous != nullptr) {
      previous->nextPtr = node->nextPtr;
    }
    ds::dsLinkedListNode_s* following = node->nextPtr;
    if (following != nullptr) {
      following->prevPtr = node->prevPtr;
    }
    node->prevPtr = nullptr;
    node->nextPtr = nullptr;
    gl::glMemFree(node);
  }
  thread::threadSpinLockUnlock(lock);
}

// The stream stacks popped empty, the tunes first.
void PopStreamStacks(sceneStreamWorkspace_s* streams) {
  while (sceneStreamGetTuneCount(streams) != 0) {
    mePopRefAtHeadOfStack(streams, sceneStreamGetTuneStack(streams));
  }
  while (sceneStreamGetAmbientCount(streams) != 0) {
    mePopRefAtHeadOfStack(streams, sceneStreamGetAmbientStack(streams));
  }
}

// The shared spare allocations of the lists (the guest's at 0x83D28DE0): their last user frees them.
void ReleaseSpareLists() {
  ds::dsList2SpareLists_s& spare = ds::dsList2SpareLists();
  std::lock_guard<std::mutex> guard(spare.lock);
  --spare.enabled;
  if (spare.enabled != 0) {
    return;
  }
  for (ds::dsList2SpareList_s* slots : {spare.fourByte, spare.twoByte}) {
    for (int i = 0; i < 16; ++i) {
      if (slots[i].base != nullptr) {
        gl::glMemFree(slots[i].base.get());
        slots[i].base = nullptr;
        slots[i].size = 0;
      }
    }
  }
}

}  // namespace

// sceneMainDestruct(scene): everything the scene holds released (the game's workspace through the game's callback,
// waiting for held fx emitters), the post process settings reset, the spare list allocations freed by their last user,
// then the scene itself freed; the camera is reset when the scene was the first of the scene stack.
void sceneMainDestruct(app::appScene_s* scene) {
  sceneMainPinataWorkspace_s* game = scene->game;
  if (game != nullptr) {
    sceneMainGetGameCallbacks()->destruct(scene, game);
    scene->game = nullptr;
  }
  ds::dsMemoryContainerDestruct(&scene->lookat.lookAtList.memoryContainer);
  FreeAndClear(scene->loadscenecontrol);
  ResetPostProcess();

  // The multiplayer pads.
  pad::padInfoRelease(reinterpret_cast<pad::padInfo_s*>(scene->multiplayer.pads.get()));
  scene->multiplayer.pads = nullptr;
  scene->multiplayer.unknown_00 = 0;
  scene->multiplayer.numPads = 0;
  scene->multiplayer.pushed = 0;
  scene->multiplayer.name[0] = 0;

  for (sceneObjHitWorkspace_s& hits : scene->objhit.workspaces) {
    FreeAndClear(hits.ignoreList);
  }
  ds::dsMemoryContainerDestruct(&scene->pathobject.pathObjectList.memoryContainer);
  for (Ptr<fx::fxNextGenEmitterGroup_s>& pool : scene->fxNextGen.lists) {
    FreeEmitterPool(pool);
    pool = nullptr;
  }
  DestroyEffects(scene->effect.lists);

  weather::weatherDestructor(&scene->weather);
  ds::dsMemoryContainerDestruct(&scene->skeletonPool.memoryContainer);
  scene->unknown_42B4 = 0;

  // The render manager's targets, once the GPU is done with them.
  render::WaitIdle();
  for (int column = 0; column < kSceneRenderManagerTargetColumns; ++column) {
    for (sceneRenderManagerTargetRow_s& row : scene->renderManager.targetRows) {
      ReleaseAndClear(row.targets[column]);
    }
  }
  rendermanager::rendermanagerClearLists(&scene->renderManager);
  scene->doneCallback = nullptr;
  FreeAndClear(scene->unknown_42D4);

  StopSounds(scene);
  sceneSfxRelease(&scene->sfx);
  // Retail tests the container's address for null before it destroys it.
  ds::dsMemoryContainerDestruct(&scene->handleWorkspace.handleMemory.memoryContainer);

  PopStreamStacks(&scene->stream);

  pad::padInfo_s* pad = static_cast<pad::padInfo_s*>(scene->fixedPad.get());
  if (pad != nullptr) {
    pad::padManagerPop(pad);
    pad::padInfoRelease(static_cast<pad::padInfo_s*>(scene->fixedPad.get()));
    scene->fixedPad = nullptr;
  }

  ReleaseSpareLists();

  gl::glMemFree(scene);
  if (scene == app::appSceneWorkspaceGetUnitScene(0)) {
    cam::camMainReset();
  }
}
DETIP_NATIVE(sub_82261948, sceneMainDestruct);

}  // namespace detip::native::scene

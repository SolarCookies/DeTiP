// scene_sfx_oneshot, native: the one shot sounds a scene plays, kept while they play so a pause reaches them.

#include <atomic>

#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_pending.h"
#include "game/thread/thread.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

sceneSfxOneShot_s* OneShotOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<sceneSfxOneShot_s*>(node);
}

}  // namespace

// sceneSfxOneShotPause(oneShot, pause): every playing one shot paused or resumed, under the lock.
void sceneSfxOneShotPause(sceneSfxOneShotWorkspace_s* oneShot, int32_t pause) {
  thread::threadSpinLock_s* lock = &oneShot->lock;
  thread::threadSpinLockLock(lock);
  const uint32_t paused = pause != 0 ? 1u : 0u;
  for (ds::dsLinkedListNode_s* node = oneShot->sceneSfxOneShotListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    audio::audioCuePause(OneShotOf(node)->sfxRef, paused);
  }
  oneShot->isPaused = pause;
  thread::threadSpinLockUnlock(lock);
}
DETIP_NATIVE(sub_8226C970, sceneSfxOneShotPause);

// sceneSfxOneShotPlay(scene, cueId, pos, dir, volume): the cue of the name played once (sceneSfxOneShotHash).
void sceneSfxOneShotPlay(app::appScene_s* scene, const char* cueId, const ml::mlVec* pos, const ml::mlVec* dir, float volume) {
  const uint32_t token = audio::audioCueIdGetToken(cueId);
  sceneSfxOneShotHash(scene, &token, pos, dir, volume);
}
DETIP_NATIVE(sub_8226C9D8, sceneSfxOneShotPlay);

// sceneSfxOneShotHash(scene, token, pos, dir, volume): unless the scene's one shots are paused, the cue of the token
// played once (at pos facing dir when placed) and kept at the end of the list while it plays.
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* pos, const ml::mlVec* dir, float volume) {
  sceneSfxOneShotWorkspace_s* oneShots = &scene->sfxOneShot;
  thread::threadSpinLock_s* lock = &oneShots->lock;
  thread::threadSpinLockLock(lock);
  if (oneShots->isPaused == 0) {
    sceneSfxOneShot_s* sound = static_cast<sceneSfxOneShot_s*>(gl::glMemAlloc(sizeof(sceneSfxOneShot_s)));
    sound->listNode.prevPtr = nullptr;
    sound->listNode.nextPtr = nullptr;
    sound->cue.hash = 0;
    sound->sfxRef = 0;
    if (&sound->cue.hash != token) {
      sound->cue.hash = *token;
    }
    uint32_t played;
    if (pos == nullptr) {
      played = audio::audioMainPlayHash(&sound->cue.hash, volume);
    } else {
      played = audio::audioMainPlayHashPosDir(&sound->cue.hash, pos, dir, volume);
    }
    sound->sfxRef = played;
    if (audio::audioCueGetPlayingStatus(played) != 0) {
      SceneListAppend(&oneShots->sceneSfxOneShotListSentinel, &sound->listNode);
    } else {
      SceneListUnlink(&sound->listNode);
      gl::glMemFree(sound);
    }
  }
  thread::threadSpinLockUnlock(lock);
}
DETIP_NATIVE(sub_8226CA28, sceneSfxOneShotHash);

// The cue a one shot of the list plays (native only, unmarked).
uint32_t sceneSfxOneShotGetCue(const sceneSfxOneShot_s* oneShot) {
  return oneShot->sfxRef;
}

}  // namespace detip::native::scene

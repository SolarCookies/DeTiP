// scene_main, native: the scene's mode and the requests to change it, and the questions asked of it (loading, paused);
// with the callbacks the game installs on every scene and the scene hooks, which main fills.

#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

// The last mode asked for, when there is one.
bool LastWantedIs(const app::appScene_s* scene, int32_t mode) {
  const int32_t changes = scene->numModeChanges;
  return changes != 0 && scene->wantedMode[changes - 1] == mode;
}

}  // namespace

// sceneMainGetGameCallbacks(): the callbacks the game installs on every scene (the guest's at 0x82C4E554), made
// cleared on first use.
sceneMainGameCallbacks_s* sceneMainGetGameCallbacks() {
  static sceneMainGameCallbacks_s* const callbacks = New<sceneMainGameCallbacks_s>();
  return callbacks;
}

// sceneMainGetHooks(): the scene hooks (the guest's at 0x82C4EB34), made cleared on first use.
sceneMainHooks_s* sceneMainGetHooks() {
  static sceneMainHooks_s* const hooks = New<sceneMainHooks_s>();
  return hooks;
}

// sceneMainGetScriptAidHook(): the hook told the aid of the script sceneSetupEnterScene opens, null when not set.
sceneSetupScriptAidHookFunc sceneMainGetScriptAidHook() {
  return sceneMainGetHooks()->scriptAid;
}

// sceneMainGetScriptHook(): the hook told the script sceneSetupEnterScene ran, null when not set.
sceneSetupScriptHookFunc sceneMainGetScriptHook() {
  return sceneMainGetHooks()->script;
}

// sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(scene): whether the scene is not playing, or is about to change
// from playing, and is not about to play.
int32_t sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(app::appScene_s* scene) {
  if (scene->mode == kSceneModePlay) {
    if (scene->numModeChanges == 0 || LastWantedIs(scene, kSceneModePlay)) {
      return 0;
    }
    return 1;
  }
  if (LastWantedIs(scene, kSceneModePlay)) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82263748, sceneMainIsPausedOrAboutToPauseButNotAboutToPlay);

// sceneMainIsLoading(scene): whether the scene's mode is one of the two loading modes (transition out and loading).
int32_t sceneMainIsLoading(app::appScene_s* scene) {
  const int32_t mode = scene->mode;
  return mode >= kSceneModeTransitionOut && mode <= kSceneModeLoading ? 1 : 0;
}
DETIP_NATIVE(sub_822637B0, sceneMainIsLoading);

// sceneMainSetMode(scene, mode): mode queued for the scene, unless it is already the mode or the last one asked for;
// a play asked for right after a pause cancels the pause instead.
void sceneMainSetMode(app::appScene_s* scene, int32_t mode) {
  const int32_t changes = scene->numModeChanges;
  if (changes == 0 && scene->mode == mode) {
    return;
  }
  if (changes > 0) {
    const int32_t last = scene->wantedMode[changes - 1];
    if (last == mode) {
      return;
    }
    if (last == kSceneModePause && mode == kSceneModePlay) {
      scene->numModeChanges = changes - 1;
      return;
    }
  }
  scene->wantedMode[changes] = mode;
  ++scene->numModeChanges;
}
DETIP_NATIVE(sub_822637D0, sceneMainSetMode);

// sceneMainIsPausedBySystem(scene): whether the guide, a lost controller or the system holds the scene paused; never
// for the ui master scene. IDA gives it the name of 82263748 too; the name here is proposed.
int32_t sceneMainIsPausedBySystem(app::appScene_s* scene) {
  if (scene != nullptr && app::appSceneGetId(scene) == app::kAppSceneIdUIMaster) {
    return 0;
  }
  if (scene->pausedByGuide != 0 || scene->pausedByController != 0) {
    return 1;
  }
  return scene->pausedBySystem != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82263840, sceneMainIsPausedBySystem);

}  // namespace detip::native::scene

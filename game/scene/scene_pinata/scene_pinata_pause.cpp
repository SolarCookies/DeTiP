// scene_pinata_pause, native: the pinata game's pause: its music cue, the pause tune on the ui master scene's streams,
// the pause menu, and the ui master scene following the guide while paused.

#include <cstdint>

#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_pending.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

constexpr const char* kPauseCue = "XACT_CUE_MUSPAUSE_PAUSE";  // 0x820DA0B0
constexpr int32_t kNoStream = -1;

// The app's scene units and the ui master scene's type.
constexpr uint32_t kAppSceneUnitCount = 5;
constexpr int32_t kAppSceneIdUIMaster = 2;

// The live session the pause asks about.
constexpr uint32_t kLiveSessionGame = 101;

// The ambient tune events the pause sends the pinata scene controller as it begins and ends.
constexpr uint32_t kTuneEventPause = 6;
constexpr uint32_t kTuneEventResume = 7;

// The pause menu's XUI scene (the star menu) and the block it is opened with (uiStarMenuInit_s): the pause menu's type
// (5), then its front end menu, 13 (PauseCouch) when the in game ui's other cursor is set up, else 9 (PauseMain), and 0
// in its talking word (+0x1C; the words between are left as the stack held them on the guest, cleared here). The block
// is the star menu's own record: in 64 bit mode its pointer word is wider, so the menu is found there and not at +4.
constexpr uint32_t kPauseMenuScene = 77;
constexpr uint32_t kPauseMenuLayoutFull = 13;
constexpr uint32_t kPauseMenuLayoutShort = 9;

// The ui master scene of the app's scene stack, null when it is not on it.
app::appScene_s* UiMasterScene() {
  for (uint32_t unit = 0; unit < kAppSceneUnitCount; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == kAppSceneIdUIMaster) {
      return app::appSceneWorkspaceGetUnitScene(unit);
    }
  }
  return nullptr;
}

// sceneMainSetMode inlined: `mode` asked for unless it is the scene's mode with nothing asked, or the last asked for.
// The play request after a pause cancels the pause (`cancelPause`, the play case only).
void AskMode(app::appScene_s* scene, int32_t mode, bool cancelPause) {
  const int32_t changes = scene->numModeChanges;
  if (changes == 0 && scene->mode == mode) {
    return;
  }
  if (changes > 0) {
    const int32_t last = scene->wantedMode[changes - 1];
    if (last == mode) {
      return;
    }
    if (cancelPause && last == kSceneModePause) {
      scene->numModeChanges = changes - 1;
      return;
    }
  }
  scene->wantedMode[changes] = mode;
  ++scene->numModeChanges;
}

}  // namespace

// The pause workspace (the guest's 0x83DBED8C), made on first use.
scenePinataPauseWorkspace_s* scenePinataPauseGetWorkspace() {
  static scenePinataPauseWorkspace_s* const workspace = New<scenePinataPauseWorkspace_s>();
  return workspace;
}

// scenePinataPauseInit(): no mode, no tune playing, the pause tune's cue looked up.
void scenePinataPauseInit() {
  scenePinataPauseWorkspace_s* const pause = scenePinataPauseGetWorkspace();
  pause->unknown_00 = -1;
  pause->mode = 0;
  pause->cue = audio::audioCueIdGetToken(kPauseCue);
  pause->streamRef = kNoStream;
}
DETIP_NATIVE(sub_82543420, scenePinataPauseInit);

// scenePinataPauseBegin(): the game paused and, unless the tutorial is released, the pause tune pushed on the ui master
// scene's streams. The guest pushes on a null scene's streams when the ui master scene is not on the stack; natively
// the tune is pushed on no streams then.
void scenePinataPauseBegin() {
  scenePiantaPauseSetMode(kPauseModePaused);
  if (ui::uiTutorialGetReleased() != 0) {
    return;
  }
  scenePinataPauseWorkspace_s* const pause = scenePinataPauseGetWorkspace();
  app::appScene_s* const scene = UiMasterScene();
  sceneStreamWorkspace_s* const streams = scene != nullptr ? &scene->stream : nullptr;
  pause->streamRef = sceneStreamStackPushTune(streams, &pause->cue, 1.0f, 0);
}
DETIP_NATIVE(sub_82543478, scenePinataPauseBegin);

// scenePinataPauseEnd(): out of the pause: the ambient tune resumed (from a pause, unless the tutorial is frozen), the
// mode back to running, and the pause tune popped off the ui master scene's streams unless no tune was played. The
// guest reads a null scene's tune count when the ui master scene is not on the stack; natively nothing is popped then.
void scenePinataPauseEnd() {
  scenePinataPauseWorkspace_s* const pause = scenePinataPauseGetWorkspace();
  const int32_t mode = pause->mode;
  if (mode != kPauseModeRunning) {
    if (mode == kPauseModePaused && ui::uiTutorialGetFrozen() == 0) {
      entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventResume);
    }
    pause->mode = kPauseModeRunning;
  }
  if (ui::uiTutorialGetReleased() != 0 || pause->streamRef == kNoStream) {
    return;
  }
  app::appScene_s* const scene = UiMasterScene();
  if (scene != nullptr) {
    sceneStreamWorkspace_s* const streams = &scene->stream;
    if (sceneStreamGetTuneCount(streams) != 0) {
      mePopRefAtHeadOfStack(streams, sceneStreamGetTuneStack(streams));
    }
  }
  pause->streamRef = kNoStream;
}
DETIP_NATIVE(sub_82543508, scenePinataPauseEnd);

// scenePinataPauseTick(): while paused in a single player game with the tutorial not released, the ui master scene
// follows the guide: paused while it is open, back to play once it closes (sceneMainSetMode inlined both times). The
// guest asks the pause of a null scene's mode fields when the ui master scene is not on the stack; natively nothing is
// asked then.
void scenePinataPauseTick() {
  if (scenePinataPauseGetWorkspace()->mode != kPauseModePaused) {
    return;
  }
  if (live::liveSessionInstIsMultiplayerGame(kLiveSessionGame) != 0) {
    return;
  }
  if (ui::uiTutorialGetReleased() != 0) {
    return;
  }
  app::appScene_s* const scene = UiMasterScene();
  if (app::appMainGetGuideActive() != 0) {
    if (scene != nullptr) {
      AskMode(scene, kSceneModePause, false);
    }
    return;
  }
  if (scene == nullptr) {
    return;
  }
  if (sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(scene) == 0) {
    return;
  }
  AskMode(scene, kSceneModePlay, true);
}
DETIP_NATIVE(sub_825435D0, scenePinataPauseTick);

// scenePiantaPauseSetMode(mode): a new pause mode. Leaving a pause resumes the ambient tune (unless the tutorial is
// frozen); entering one opens the pause menu over the in game ui and pauses the ambient tune.
void scenePiantaPauseSetMode(int32_t mode) {
  scenePinataPauseWorkspace_s* const pause = scenePinataPauseGetWorkspace();
  const int32_t current = pause->mode;
  if (mode == current) {
    return;
  }
  if (current == kPauseModePaused && ui::uiTutorialGetFrozen() == 0) {
    entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventResume);
  }
  pause->mode = mode;
  if (mode != kPauseModePaused) {
    return;
  }
  void* const owner = ui::uiGameGetIngameAllsObj();
  ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
  if (xui != nullptr) {
    ui::uiStarMenuInit_s data{};
    data.type = ui::kStarMenuPause;
    // The in game ui scene's pinata workspace: the full layout once its other cursor is set up. The guest tests the
    // block's address after adding its offset, so the test never fails, and reads low memory without a workspace;
    // natively a scene without one gets the short layout.
    const app::appScene_s* const ingame = ui::uiXuiSystemGetIngameScene(xui);
    uint32_t layout = kPauseMenuLayoutShort;
    if (ingame != nullptr && ingame->game != nullptr && ingame->game->cursorTargets.cursorOther != nullptr) {
      layout = kPauseMenuLayoutFull;
    }
    data.pauseMode = layout;
    data.talking = 0;
    ui::uiXuiSystemOpenScene(xui, kPauseMenuScene, &data, ui::uiSystemInstGetUserIndex(), owner, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
  }
  if (ui::uiTutorialGetFrozen() == 0) {
    entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventPause);
  }
}
DETIP_NATIVE(sub_82543728, scenePiantaPauseSetMode);

}  // namespace detip::native::scene

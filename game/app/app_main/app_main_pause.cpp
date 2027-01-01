// app_main_pause, native: the game's pause state (stage 1 game/app/app_main/app_main_pause.cpp): pausing stops every
// scene and the pad rumble, unpausing lets them go again (unless the guide still holds them).

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_support.h"

namespace detip::native::app {

namespace {

// The debug hooks pausing and unpausing call.
constexpr uint32_t kDebugHookPaused = 32;
constexpr uint32_t kDebugHookUnpaused = 33;

// Leaving the paused mode, as meAppMainPauseSetMode does: the scenes unpaused unless the guide is up, and the rumble
// let go.
void LeavePaused() {
  if (appMainGuideGetInst()->mode == kGuideModeInactive) {
    appSceneUnpauseAllScenes();
  }
  pad::padHardwareRumblePause() = 0;
  debug::debugHookCall(kDebugHookUnpaused, nullptr);
}

}  // namespace

// appMainPauseInit(): the pause made inactive (meAppMainPauseSetMode(Inactive), inlined), unpausing first when the game
// was paused.
void appMainPauseInit() {
  appMainPauseWorkspace_s* pause = appMainPauseGetWorkspace();
  const int32_t mode = pause->mode;
  if (mode == kPauseModeInactive) {
    return;
  }
  if (mode == kPauseModePaused) {
    LeavePaused();
  }
  pause->mode = kPauseModeInactive;
}
DETIP_NATIVE(sub_821C8970, appMainPauseInit);

// meAppMainPauseSetMode(mode): the pause mode changed: leaving paused unpauses; entering paused pauses every scene (not
// in a multiplayer game) and the rumble.
void meAppMainPauseSetMode(uint32_t mode) {
  appMainPauseWorkspace_s* pause = appMainPauseGetWorkspace();
  if (static_cast<int32_t>(mode) == pause->mode) {
    return;
  }
  if (pause->mode == kPauseModePaused) {
    LeavePaused();
  }
  pause->mode = static_cast<int32_t>(mode);
  if (static_cast<int32_t>(mode) != kPauseModePaused) {
    return;
  }
  if (!support::IsMultiplayerGame()) {
    appScenePauseAllScenes();
  }
  pad::padHardwareRumblePause() = 1;
  debug::debugHookCall(kDebugHookPaused, nullptr);
}
DETIP_NATIVE(sub_821C89E8, meAppMainPauseSetMode);

}  // namespace detip::native::app

// app_main_nocontroller, native: the missing controller screen (stage 1 game/app/app_main/app_main_nocontroller.cpp):
// when the player's pad is gone the game halts behind the NoController scene, and resumes once a pad is back.

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_support.h"
#include "game/ds/ds_list_rest.h"
#include "game/ui/ui_xui/ui_xui.h"

namespace detip::native::app {

namespace {

constexpr uint32_t kNoControllerScene = 146;  // the scene id OpenScene takes
constexpr uint32_t kNoHandle = 0xFFFFFFFF;

// The draw flag the halt raises, and the debug hooks it calls.
constexpr uint32_t kDrawFlagHalted = 4;
constexpr uint32_t kDebugHookHalt = 28;
constexpr uint32_t kDebugHookResume = 29;

}  // namespace

// meShouldWeHalt(unused): true when the game should halt for a missing pad: the pads are not both held, neither pad
// manager unit is all connected, halting is not disabled, and no save or load forbids it.
int32_t meShouldWeHalt(int32_t unused) {
  if (pad::padManagerGetHoldCount(0) != 0 && pad::padManagerGetHoldCount(1) != 0) {
    return 0;
  }
  void* disconnected = nullptr;
  if (pad::padManagerIsActiveConnected(&disconnected, 0) != 0 && pad::padManagerIsActiveConnected(&disconnected, 1) != 0) {
    return 0;
  }
  if (appMainNoControllerGetInst()->haltDisabled != 0) {
    return 0;
  }
  if (serialise::serialiseManagerGetBusy() == 0) {
    return 1;
  }
  return serialise::serialiseManagerGetStage() != 0 ? 0 : 1;
}
DETIP_NATIVE(sub_821C8640, meShouldWeHalt);

// meSetModeNoController(mode): the screen's mode changed. Leaving halted closes the NoController scene, tells every
// scene controller the game resumes and unpauses what the halt paused; entering halted opens the scene, pauses
// everything (unless the game is paused already) and tells the scene controllers.
void meSetModeNoController(uint32_t mode) {
  appMainNoControllerInst_s* inst = appMainNoControllerGetInst();
  if (mode == inst->mode) {
    return;
  }
  if (inst->mode == kNoControllerModeHalted) {
    uint32_t* flags = render::drawGetFlagsInternalSet();
    inst->isHalted = 0;
    *flags &= ~kDrawFlagHalted;
    debug::debugHookCall(kDebugHookResume, nullptr);
    const uint32_t handle = inst->handle;
    if (static_cast<int32_t>(handle) != -1) {
      // The scene object of the handle (XuiHandleManager_c_GetObj, then XuiObjectFromHandle). The original also looks
      // up the NoController and XuiScene classes once into globals nothing reads; the native lookup needs neither.
      const ui::uiXuiHandle object = ui::uiXuiHandleManagerGetObj(ui::uiSystemInstGetXuiSystem()->handleManager, handle);
      ui::uiXuiScene_s* const scene = ui::XuiClass_Scene__GetObjectFromHandle(object);
      if (scene != nullptr) {
        ui::XuiClass_Scene__Close(scene);
      }
    }
    inst->handle = kNoHandle;
    obj::objMsg_s resumed;
    obj::objMsgInit(&resumed, kMsgNoControllerResumed);
    appSceneSendMsgToAllSceneControllersInAllScenes(&resumed);
    appSceneUnpauseAllScenesAfterNoController();
  }
  inst->mode = mode;
  if (mode != kNoControllerModeHalted) {
    return;
  }
  uint32_t* flags = render::drawGetFlagsInternalSet();
  inst->isHalted = 1;
  *flags |= kDrawFlagHalted;
  debug::debugHookCall(kDebugHookHalt, nullptr);
  inst->handle = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kNoControllerScene, nullptr, ui::uiSystemGetSignedInUser(), nullptr, 0u, kNoHandle, 0u, 0u, 0u, 0u);
  if (appMainPauseGetWorkspace()->mode != kPauseModePaused) {
    meAppMainNoControllerPauseEverything();
  }
  obj::objMsg_s halted;
  obj::objMsgInit(&halted, kMsgNoControllerHalted);
  appSceneSendMsgToAllSceneControllersInAllScenes(&halted);
}
DETIP_NATIVE(sub_821C86F8, meSetModeNoController);

// meAppMainNoControllerPauseEverything(): every scene asked to pause and flagged as paused for the missing pad. Not in
// a multiplayer game, which answers 0; else 1.
int32_t meAppMainNoControllerPauseEverything() {
  if (support::IsMultiplayerGame()) {
    return 0;
  }
  support::PauseScenesAndFlag(&appScene_s::pausedByController);
  return 1;
}
DETIP_NATIVE(sub_821C8870, meAppMainNoControllerPauseEverything);

}  // namespace detip::native::app

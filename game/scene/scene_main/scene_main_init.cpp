// scene_main_init, native: the scene's draw passes, and what the game sets up once before its first scene.

#include <bit>
#include <cstddef>

#include "game/app/app.h"
#include "game/ds/ds_list.h"
#include "game/light/light.h"
#include "game/render/render_device.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr float kMillisecondsToSeconds = std::bit_cast<float>(0x3A83126Fu);  // 0x8204A4A0, 0.001

// The ui's orthographic avatar list (uiSystemInst_s.orthoAvatars): its blocks, an avatar's address each, and how many
// it grows by.
constexpr int32_t kFocusListBlockSize = static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>));  // 4 on the guest
constexpr int32_t kFocusListAllocSize = 10;

// The arguments of the ui pass's draw, and the controllers' scene draw before and after the opaque pass.
constexpr uint32_t kPassScene = 0;
constexpr uint32_t kPassUi = 1;
constexpr uint32_t kDrawSceneBeforeOpaque = 1;
constexpr uint32_t kDrawSceneAfterOpaque = 2;

constexpr uint32_t kHookDraw = 10;

// The screen saver's activity flags (sceneScreenSaver_s.activity): a button, a trigger, the left stick, the right
// stick.
constexpr int kActivityButton = 0;
constexpr int kActivityTrigger = 1;
constexpr int kActivityLeftStick = 2;
constexpr int kActivityRightStick = 3;

// Every controller of the scene's list drawn into the scene pass (its class's drawScene), each reading its next link
// first.
void DrawControllers(app::appScene_s* scene, uint32_t drawParams) {
  ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr;
  while (node != nullptr) {
    sceneControlObjInst_s* controller = reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, listNode));
    node = node->nextPtr;
    const sceneControlObjFunc_s* funcs = reinterpret_cast<const sceneControlObjFunc_s*>(controller->objInstance.func.get());
    funcs->drawScene(controller, drawParams);
  }
}

}  // namespace

// sceneMainDrawScene(scene, pass, sortList): pass 0 draws the scene (the controllers before and after its opaque pass,
// the sorted 2.5D list, the light shafts, the draw debug hook); pass 1 draws the ui. The device state the original sets
// for the ui pass (its constants and two render state bits) is the renderer's records' own natively.
void sceneMainDrawScene(app::appScene_s* scene, uint32_t pass, draw::draw25dSortedList_s* sortList) {
  if (pass == kPassUi) {
    ui::uiSystemDraw(0, 0, 1);
    return;
  }
  if (pass > kPassUi) {
    return;
  }
  // The controllers' draws made by hand on the main device go into the opaque pass ahead of the models, and those after
  // the opaque pass (the cursors' 2.5D sprites) into the 2.5D pass, ahead of the sorted sprites the original draws
  // next (natively the device needs to be told which pass it draws in; render_device_draw.h).
  gpu::D3DDevice* const device = render::renderGetDevice();
  render::renderDeviceSetMainPass(device, render::PassId::kOpaque);
  DrawControllers(scene, kDrawSceneBeforeOpaque);
  render::renderDeviceSetMainPass(device, render::PassId::kCount);
  meOpaquePass(scene, kPassScene, sortList);
  render::renderDeviceSetMainPass(device, render::PassId::kDraw25d);
  DrawControllers(scene, kDrawSceneAfterOpaque);
  render::renderDeviceSetMainPass(device, render::PassId::kCount);
  draw::draw25dSortedListDraw(sortList);
  // The light shafts are the main device's draws after the sorted sprites, so they go into the 2.5D pass after them.
  render::renderDeviceSetMainPass(device, render::PassId::kDraw25d);
  light::lightMainDrawRequiredLightShafts();
  render::renderDeviceSetMainPass(device, render::PassId::kCount);
  debug::debugHookCall(kHookDraw, scene);
}
DETIP_NATIVE(sub_82261EC8, sceneMainDrawScene);

// sceneMainInitGame(): the global light source override and the point light list cleared, the light shadows set up,
// the ui's orthographic avatar list made (and its hooks' context asked of its callback), and the screen saver armed
// with the cutscene screen's delay when it has one (a delay below 0 quits to the launcher).
void sceneMainInitGame() {
  light::lightShadowGetGlobalLightSourceOverrideData()->active = 0;
  light::lightMainGetWorkspace()->pointLightList = nullptr;
  *light::lightShadowGetOverrideSpare() = 0;
  light::lightShadowInit();
  ui::uiSystemInst_s* ui = ui::uiSystemGetInst();
  ui->user = 0;
  ds::dsList_s* list = ds::dsListAllocX(kFocusListBlockSize, kFocusListAllocSize);
  const ui::uiSystemMakeContextFunc makeContext = ui->callbacks.onInit;
  ui->orthoAvatars = list;
  ui->hookContext = nullptr;
  ui->scene = nullptr;
  if (makeContext != nullptr) {
    ui->hookContext = makeContext();
  }
  ui->capturePending = 0;
  if (app::appMainGetDemoMode() == 0 || app::appMainGetDemoLaunchData() == nullptr) {
    return;
  }
  const int32_t delay = app::appMainGetDemoLaunchData()->attractDelay;
  if (delay < 0) {
    app::mainQuitToLauncher();
  }
  if (delay <= 0) {
    return;
  }
  sceneScreenSaver_s* screenSaver = sceneMainGetScreenSaver();
  screenSaver->clock = 0.0f;
  screenSaver->length = 0.0f;
  screenSaver->activity[kActivityButton] = 0;
  screenSaver->start = 0.0f;
  screenSaver->activity[kActivityTrigger] = 0;
  screenSaver->activity[kActivityLeftStick] = 0;
  screenSaver->wait = static_cast<float>(delay) * kMillisecondsToSeconds;
  screenSaver->end = screenSaver->wait;
  screenSaver->activity[kActivityRightStick] = 0;
  screenSaver->state = kSceneScreenSaverWaiting;
}
DETIP_NATIVE(sub_82261FD0, sceneMainInitGame);

}  // namespace detip::native::scene

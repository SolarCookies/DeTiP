// ui_xui_ingame_remotecamera, native: IngameRemoteCamera, the scene every remote view (animal, cutscene, fight, mate)
// derives from. While it is up the cursors' tasks stop, the toggle ability is gone, the player's activity says a remote
// camera runs and the view counts in the current can do set; the back and accept buttons end the view (unless the view
// goes on by itself), and the caller is called back once as it hides.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_scene_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera.h"

namespace detip::native::ui {

namespace {

// The player's activity while a remote camera runs.
constexpr uint32_t kActivityRemoteCamera = 5;

// The can do counters a view holds in the current set besides every hold (kCanDoTotal): the open views (+168) and the
// counted ones (+172).
constexpr uint32_t kCanDoViews = 168;
constexpr uint32_t kCanDoCountedViews = 172;

// The game messages the base reads: the scene closed (707), one left unhandled (660) and a button (295) of back (81),
// accept (82) or the camera toggle (95, an ability too).
constexpr uint32_t kMsgCloseRemoteCamera = 707;
constexpr uint32_t kMsgUnhandled = 660;
constexpr uint32_t kMsgButton = 295;
constexpr int32_t kButtonBack = 81;
constexpr int32_t kButtonAccept = 82;
constexpr int32_t kButtonToggle = 95;

// The result the caller is told: 1, or 3 when the view was accepted.
constexpr uint32_t kResultDone = 1;
constexpr uint32_t kResultAccepted = 2;
constexpr uint32_t kCallbackLast = 0xFFFFFFFFu;

uiXuiClassStatics_s g_remoteCameraClass;          // 0x83D21600, 0x83D215FC
uiXuiClassStatics_s g_remoteCameraAnimalClass;    // 0x83D215E0, 0x83D215DC
uiXuiClassStatics_s g_remoteCameraCutsceneClass;  // 0x83D215E8, 0x83D215E4
uiXuiClassStatics_s g_remoteCameraMateClass;      // 0x83D215F8, 0x83D215F4

void ModifyAbility(uiIngameRemoteCamera_s* self, int32_t ability, uint32_t value) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, static_cast<uint32_t>(ability), value);
}

// A can do counter of the current set and the set's every hold count raised, for sets 0 and 1.
void CountView(uint32_t offset) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return;
  }
  *uiGameCanDoGetCount(set, offset) += 1;
  *uiGameCanDoGetCount(set, kCanDoTotal) += 1;
}

// A counter lowered where it is above 0. Returns whether it was.
bool Uncount(int32_t set, uint32_t offset) {
  int32_t* count = uiGameCanDoGetCount(set, offset);
  if (*count <= 0) {
    return false;
  }
  *count -= 1;
  return true;
}

// The do nothing functions the base fills its extra slots with (rex_Null answers 0, nullsub_1 does nothing).
uint32_t ReturnZero(uiIngameRemoteCamera_s*) {
  return 0;
}

void DoNothing(uiIngameRemoteCamera_s*) {
}

void DoNothingInit(uiIngameRemoteCamera_s*, uint32_t) {
}

void DoNothingUpdate(uiIngameRemoteCamera_s*, float) {
}

}  // namespace

// vtbl_IngameRemoteCamera (0x82157E90): the pinata scene's table with the base's OnInit, OnDestroy, OnTick, OnClosing,
// OnCloseHide and GameMessageHandler, and its seven slots past +0x98 doing nothing (the back press handler answers 0).
const uiIngameRemoteCameraFuncs_s* IngameRemoteCameraGetFuncs() {
  return ClassTable<uiIngameRemoteCameraFuncs_s>([](uiIngameRemoteCameraFuncs_s& table) {
    table.scene = *XuiClass_Scene_PinataGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameRemoteCamera__OnInit(SceneAs<uiIngameRemoteCamera_s>(scene), static_cast<const uiGameRemoteCameraInit_s*>(init)); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { IngameRemoteCamera__OnDestroy(SceneAs<uiIngameRemoteCamera_s>(scene)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float seconds) { IngameRemoteCamera__OnTick(SceneAs<uiIngameRemoteCamera_s>(scene), seconds); };
    table.scene.onCloseStart = +[](uiXuiScene_s* scene, uint32_t) { IngameRemoteCamera__OnClosing(SceneAs<uiIngameRemoteCamera_s>(scene)); };
    table.scene.onClosed = +[](uiXuiScene_s* scene) { IngameRemoteCamera__OnCloseHide(SceneAs<uiIngameRemoteCamera_s>(scene)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameRemoteCamera__GameMessageHandler(SceneAs<uiIngameRemoteCamera_s>(scene), msg); };
    table.handleBackPress = ReturnZero;
    table.slotA0 = DoNothing;
    table.destroyManualCameraView = DoNothing;
    table.initAutoCameraView = DoNothingInit;
    table.destroyAutoCameraView = DoNothing;
    table.updateAutoCameraView = DoNothingUpdate;
    table.updateManualCameraView = DoNothingUpdate;
  });
}

cursor::cursorInst_s* IngameRemoteCameraGardenCursor(app::appScene_s* scene) {
  return BorderSceneCursor(scene, 0);
}

cursor::cursorInst_s* IngameRemoteCameraCameraCursor(cursor::cursorInst_s* cursor) {
  if (cursor->couch != 0) {
    return cursor::cursorInstGetPartnerCursor(cursor);
  }
  return cursor;
}

void IngameRemoteCameraHoldCursorView(cursor::cursorInst_s* cursor, int32_t cursor::cursorLocks_s::*lock) {
  int32_t& held = cursor->locks.*lock;
  if (held == 0) {
    const int32_t holds = cursor->holdCount;
    held = 1;
    cursor->holdCount = holds + 1;
  }
}

void IngameRemoteCameraReleaseCursorView(cursor::cursorInst_s* cursor, int32_t cursor::cursorLocks_s::*lock) {
  int32_t& held = cursor->locks.*lock;
  if (held != 0) {
    const int32_t holds = cursor->holdCount;
    held = 0;
    cursor->holdCount = holds - 1;
  }
}

float IngameRemoteCameraGardenBound(const uiIngameRemoteCamera_s* self) {
  const int32_t halfWidth = self->scene.scene.system->scene->game->garden->gardenMaxHalfWidth;
  return static_cast<float>(halfWidth);
}

void IngameRemoteCameraBoundCamera(const uiIngameRemoteCamera_s* self, avatar::avatarInst_s* pincam, avatar::avatarInst_s* avatar) {
  const float bound = IngameRemoteCameraGardenBound(self);
  const float max[2] = {bound, bound};
  const float min[2] = {-bound, -bound};
  support::supportCameronBoundedCam(&pincam->objectInstance, avatar, min, max);
}

// IngameRemoteCamera::CreateInstance(handle, out): a new remote camera (the base class is never shown on its own: no
// scene constructor runs, the handle field is cleared first). kXuiOk, or kXuiOutOfMemory.
int32_t IngameRemoteCamera__CreateInstance(uiXuiHandle object, void** out) {
  uiIngameRemoteCamera_s* camera = AllocInstance<uiIngameRemoteCamera_s>(out);
  if (camera == nullptr) {
    return kXuiOutOfMemory;
  }
  camera->scene.scene.handle = 0;
  camera->scene.scene.vtable = &IngameRemoteCameraGetFuncs()->scene;
  camera->scene.scene.handle = object;
  *out = camera;
  return kXuiOk;
}
DETIP_NATIVE(sub_82630848, IngameRemoteCamera__CreateInstance);

// IngameRemoteCamera::OnInit(this, initData): the cursors' tasks stopped (message 313), the callback and flags taken
// from the init data, the toggle ability taken away, the auto view started as the first, the back ability set as the
// view may be left and accept as it may also close, the player's activity set, and the view counted in the current can
// do set (among the counted views too when it counts). Returns 1.
uint32_t IngameRemoteCamera__OnInit(uiIngameRemoteCamera_s* self, const uiGameRemoteCameraInit_s* initData) {
  support::supportPinataMsg_Send_CursorToolStopTasks(1, 1);
  // The ui game's init blocks type the callback as a one argument done function; it is told three.
  self->callback = reinterpret_cast<uiIngameRemoteCameraCallback>(reinterpret_cast<void (*)()>(initData->done.get()));
  self->callbackContext = initData->context;
  self->cleanedUp = 0;
  self->accepted = 0;
  self->viewScene = nullptr;
  self->closes = initData->closes;
  self->autoView = 1;
  ModifyAbility(self, kButtonToggle, 0);
  IngameRemoteCameraFuncsOf(self)->initAutoCameraView(self, 1);
  self->canLeave = initData->canLeave;
  ModifyAbility(self, kButtonBack, initData->canLeave);
  const uint32_t canAccept = (initData->canLeave != 0 && initData->closes != 0) ? 1u : 0u;
  ModifyAbility(self, kButtonAccept, canAccept);
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityRemoteCamera, 1);
  if (self->counted != 0) {
    CountView(kCanDoCountedViews);
  }
  CountView(kCanDoViews);
  return 1;
}
DETIP_NATIVE(sub_826308B8, IngameRemoteCamera__OnInit);

// IngameRemoteCamera::OnDestroy(this): the activity ended, the view uncounted (each count only while above 0, for sets
// 0 and 1) and the view cleaned up.
void IngameRemoteCamera__OnDestroy(uiIngameRemoteCamera_s* self) {
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityRemoteCamera, 0);
  int32_t set = uiGameCanDoGetCurrentSet();
  if (self->counted != 0 && (set == 0 || set == 1)) {
    const int32_t counted = set;
    if (Uncount(counted, kCanDoCountedViews)) {
      set = uiGameCanDoGetCurrentSet();
    }
    if (Uncount(counted, kCanDoTotal)) {
      set = uiGameCanDoGetCurrentSet();
    }
  }
  if (set == 0 || set == 1) {
    Uncount(set, kCanDoViews);
    Uncount(set, kCanDoTotal);
  }
  IngameRemoteCamera___MeCleanUp(self);
}
DETIP_NATIVE(sub_82630A18, IngameRemoteCamera__OnDestroy);

// IngameRemoteCamera::OnCloseHide(this): the caller called back once with its context and the result (3 when the view
// was accepted, else 1).
void IngameRemoteCamera__OnCloseHide(uiIngameRemoteCamera_s* self) {
  const uiIngameRemoteCameraCallback callback = self->callback;
  if (callback == nullptr) {
    return;
  }
  const uint32_t result = (self->accepted != 0 ? kResultAccepted : 0u) + kResultDone;
  callback(self->callbackContext, result, kCallbackLast);
  self->callback = nullptr;
}
DETIP_NATIVE(sub_82630B08, IngameRemoteCamera__OnCloseHide);

// IngameRemoteCamera::_MeCleanUp(this): once, the running view destroyed (the auto one or the manual one) and the
// table's close hide run (the caller called back).
void IngameRemoteCamera___MeCleanUp(uiIngameRemoteCamera_s* self) {
  if (self->cleanedUp != 0) {
    return;
  }
  const uiIngameRemoteCameraFuncs_s* funcs = IngameRemoteCameraFuncsOf(self);
  if (self->autoView != 0) {
    funcs->destroyAutoCameraView(self);
  } else {
    funcs->destroyManualCameraView(self);
  }
  IngameRemoteCameraFuncsOf(self)->scene.onClosed(&self->scene.scene);
  self->cleanedUp = 1;
}
DETIP_NATIVE(sub_82630B68, IngameRemoteCamera___MeCleanUp);

// IngameRemoteCamera::OnClosing(this): a scene that takes the focus and has it leaves the focus stack, then the view
// is cleaned up.
void IngameRemoteCamera__OnClosing(uiIngameRemoteCamera_s* self) {
  uiXuiScene_s* scene = &self->scene.scene;
  if (scene->takesFocus != 0 && scene->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
  }
  IngameRemoteCamera___MeCleanUp(self);
}
DETIP_NATIVE(sub_82630BE0, IngameRemoteCamera__OnClosing);

// IngameRemoteCamera::GameMessageHandler(this, msg): message 707 closes the view, 660 is left unhandled; a button of
// back or accept asks the view (its back press handler) whether it goes on, else closes it (accepted for accept), and
// is handled; the toggle ends the manual view and starts the auto one, taking the toggle away. Then the pinata scene's
// own handling.
void IngameRemoteCamera__GameMessageHandler(uiIngameRemoteCamera_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  auto* button = reinterpret_cast<uiXuiButtonActionMsg_s*>(msg);
  if (id == kMsgCloseRemoteCamera) {
    XuiClass_Scene__Close(&self->scene.scene);
  } else if (id == kMsgUnhandled) {
    // The alerts bar's switch proposal (660), its answer at +12 (not the action's, after its trigger pointer).
    reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg)->accepted = 0;
  } else if (id == kMsgButton && button->action != nullptr) {
    const int32_t choice = *button->action;
    if (choice == kButtonBack) {
      if (IngameRemoteCameraFuncsOf(self)->handleBackPress(self) == 0) {
        self->accepted = 0;
        XuiClass_Scene__Close(&self->scene.scene);
      }
      button->handled = 1;
    } else if (choice == kButtonAccept) {
      if (IngameRemoteCameraFuncsOf(self)->handleBackPress(self) == 0) {
        self->accepted = 1;
        XuiClass_Scene__Close(&self->scene.scene);
      }
      button->handled = 1;
    } else if (choice == kButtonToggle) {
      IngameRemoteCameraFuncsOf(self)->destroyManualCameraView(self);
      IngameRemoteCameraFuncsOf(self)->initAutoCameraView(self, 0);
      self->autoView = 1;
      ModifyAbility(self, kButtonToggle, 0);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_82630C40, IngameRemoteCamera__GameMessageHandler);

// IngameRemoteCamera::OnTick(this, seconds): until cleaned up, the running view updates (the auto one or the manual
// one).
void IngameRemoteCamera__OnTick(uiIngameRemoteCamera_s* self, float seconds) {
  if (self->cleanedUp != 0) {
    return;
  }
  const uiIngameRemoteCameraFuncs_s* funcs = IngameRemoteCameraFuncsOf(self);
  if (self->autoView != 0) {
    funcs->updateAutoCameraView(self, seconds);
  } else {
    funcs->updateManualCameraView(self, seconds);
  }
}
DETIP_NATIVE(sub_82630DA0, IngameRemoteCamera__OnTick);

// IngameRemoteCamera::SetMoveAbilities(this, canLeave) (name proposed): the back ability set, and accept with it when
// the view may also close.
void IngameRemoteCamera__SetMoveAbilities(uiIngameRemoteCamera_s* self, uint32_t canLeave) {
  ModifyAbility(self, kButtonBack, canLeave);
  const uint32_t canAccept = (canLeave != 0 && self->closes != 0) ? 1u : 0u;
  ModifyAbility(self, kButtonAccept, canAccept);
}
DETIP_NATIVE(sub_82630DD8, IngameRemoteCamera__SetMoveAbilities);

// uiXuiIngameRemoteCameraRegisterClasses(): the remote camera and its animal and cutscene views registered over
// XuiScene, then the fight view's own registration, then the mate view; all destroyed by XuiShared's DestroyInstance.
void uiXuiIngameRemoteCameraRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"IngameRemoteCamera", u"XuiScene", IngameRemoteCamera__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_remoteCameraClass},                          // 0x8214CD94
      {u"IngameRemoteCameraAnimal", u"XuiScene", IngameRemoteCameraAnimal__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_remoteCameraAnimalClass},        // 0x82157ACC
      {u"IngameRemoteCameraCutscene", u"XuiScene", IngameRemoteCameraCutscene__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_remoteCameraCutsceneClass},  // 0x821298D0
  };
  const uiXuiClassRegistration_s mateClasses[] = {
      {u"IngameRemoteCameraMate", u"XuiScene", IngameRemoteCameraMate__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_remoteCameraMateClass},  // 0x82131328
  };
  RegisterClasses(classes);
  uiXuiIngameRemoteCameraFightRegisterClasses();
  RegisterClasses(mateClasses);
}
DETIP_NATIVE(sub_82630E40, uiXuiIngameRemoteCameraRegisterClasses);

}  // namespace detip::native::ui

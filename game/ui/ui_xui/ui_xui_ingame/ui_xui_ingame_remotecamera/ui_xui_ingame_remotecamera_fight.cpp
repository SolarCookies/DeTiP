// ui_xui_ingame_remotecamera_fight, native: IngameRemoteCameraFight (scene 34), the remote view of a fight between two
// animals: the garden cursor's pincam locks onto the pair inside the garden's bounds, follows the winner once there is
// one, and the cursor is left halfway between them when the view ends.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_pincam_types.h"
#include "game/obj/obj.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera_pending.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneFight = 34;

constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgFightWinner = 671;  // name proposed
constexpr uint32_t kMsgLockToFight = 234;  // the pincam locked onto two avatars inside bounds

// The scene states before its close (0 and 1): the winner is followed only then.
constexpr uint32_t kStateClosing = 2;

uiXuiClassStatics_s g_remoteCameraFightClass;  // 0x83D215F0, 0x83D215EC

// A fighter removed (160) or the winner (671): the avatar after the id.
struct uiFighterMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// The pincam's lock on a fight (234): the two fighters and the bounds, (minX, minY) to (maxX, maxY).
struct uiLockToFightMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> fighterA;  // +4
  Ptr<avatar::avatarInst_s> fighterB;  // +8
  float minX;                          // +12
  float minY;                          // +16
  float maxX;                          // +20
  float maxY;                          // +24
};

uiIngameRemoteCameraFight_s* FightOf(uiIngameRemoteCamera_s* camera) {
  return reinterpret_cast<uiIngameRemoteCameraFight_s*>(camera);
}

// vtbl_IngameRemoteCameraFight (0x82157D20): the remote camera's table with the fight view's OnInit and
// GameMessageHandler and its auto view's init and destroy.
const uiIngameRemoteCameraFuncs_s* FightTable() {
  return ClassTable<uiIngameRemoteCameraFuncs_s>([](uiIngameRemoteCameraFuncs_s& table) {
    table = *IngameRemoteCameraGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameRemoteCameraFight__OnInit(SceneAs<uiIngameRemoteCameraFight_s>(scene), static_cast<const uiGameFightCameraInit_s*>(init)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameRemoteCameraFight__GameMessageHandler(SceneAs<uiIngameRemoteCameraFight_s>(scene), msg); };
    table.initAutoCameraView = +[](uiIngameRemoteCamera_s* camera, uint32_t) { IngameRemoteCameraFight__InitAutoCameraView(FightOf(camera)); };
    table.destroyAutoCameraView = +[](uiIngameRemoteCamera_s* camera) { IngameRemoteCameraFight__DestroyAutoCameraView(FightOf(camera)); };
  });
}

}  // namespace

// IngameRemoteCameraFight::CreateInstance(handle, out): a new fight view (scene 34), not counted. kXuiOk, or
// kXuiOutOfMemory.
int32_t IngameRemoteCameraFight__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiIngameRemoteCameraFight_s>(object, out, kSceneFight, &FightTable()->scene, [](uiIngameRemoteCameraFight_s* view) { view->base.counted = 0; });
}
DETIP_NATIVE(sub_8262FAF0, IngameRemoteCameraFight__CreateInstance);

// IngameRemoteCameraFight::OnInit(this, initData): the two fighters taken, the binoculars shown and the border hidden
// or the other way round, then the remote camera's init. Returns 1.
uint32_t IngameRemoteCameraFight__OnInit(uiIngameRemoteCameraFight_s* self, const uiGameFightCameraInit_s* initData) {
  uiXuiHandle binoculars = 0;
  uiXuiHandle border = 0;
  self->fighterA = initData->fighterA;
  self->fighterB = initData->fighterB;
  uiXuiElementGetChildById(self->base.scene.scene.handle, u"binoculars", &binoculars);  // 0x82157BE8
  uiXuiElementGetChildById(self->base.scene.scene.handle, u"border", &border);          // 0x82157530
  XuiElementSetShow(binoculars, initData->binoculars);
  XuiElementSetShow(border, initData->binoculars == 0 ? 1u : 0u);
  IngameRemoteCamera__OnInit(&self->base, &initData->camera);
  return 1;
}
DETIP_NATIVE(sub_8262FB68, IngameRemoteCameraFight__OnInit);

// IngameRemoteCameraFight::GameMessageHandler(this, msg): after the remote camera's handling, a removed fighter ends
// the view; a winner becomes the one followed (while the scene is still shown or opening, the pincam bound to follow
// it inside the garden). The original reads through null for a garden without a cursor; natively the bound is skipped.
void IngameRemoteCameraFight__GameMessageHandler(uiIngameRemoteCameraFight_s* self, obj::objMsg_s* msg) {
  IngameRemoteCamera__GameMessageHandler(&self->base, msg);
  const uint32_t id = msg->id;
  avatar::avatarInst_s* fighter = reinterpret_cast<const uiFighterMsg_s*>(msg)->avatar;
  if (id == kMsgAvatarRemoved) {
    if (self->fighterA == fighter || self->fighterB == fighter) {
      self->fighterA = nullptr;
      self->fighterB = nullptr;
      XuiClass_Scene__Close(&self->base.scene.scene);
    }
  } else if (id == kMsgFightWinner) {
    if (self->fighterA == fighter || self->fighterB == fighter) {
      const uint32_t state = static_cast<uint32_t>(self->base.scene.scene.state);
      self->fighterA = fighter;
      self->fighterB = nullptr;
      if (state >= kStateClosing) {
        return;
      }
      cursor::cursorInst_s* cursor = IngameRemoteCameraGardenCursor(self->base.viewScene);
      if (cursor == nullptr) {
        return;
      }
      IngameRemoteCameraBoundCamera(&self->base, IngameRemoteCameraCameraCursor(cursor)->camera->avatar, self->fighterA);
    }
  }
}
DETIP_NATIVE(sub_8262FC10, IngameRemoteCameraFight__GameMessageHandler);

// IngameRemoteCameraFight::InitAutoCameraView(this): the fighters' garden kept, its cursor's camera held for the fight
// views (its lock +3792) and locked onto the fight. The original reads through null for a garden without a cursor;
// natively that skips the hold and the lock.
void IngameRemoteCameraFight__InitAutoCameraView(uiIngameRemoteCameraFight_s* self) {
  app::appScene_s* garden = self->fighterA->scene;
  self->base.viewScene = garden;
  cursor::cursorInst_s* cursor = IngameRemoteCameraGardenCursor(garden);
  if (cursor == nullptr) {
    return;
  }
  IngameRemoteCameraHoldCursorView(cursor, &cursor::cursorLocks_s::unknown_3792);
  IngameRemoteCameraFight___MeLockCameraToFight(self);
}
DETIP_NATIVE(sub_8262FD50, IngameRemoteCameraFight__InitAutoCameraView);

// IngameRemoteCameraFight::DestroyAutoCameraView(this): with the garden's cursor, the hold given back, the cursor moved
// halfway between the two fighters when both are there, and its camera reset.
void IngameRemoteCameraFight__DestroyAutoCameraView(uiIngameRemoteCameraFight_s* self) {
  if (self->base.viewScene == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = IngameRemoteCameraGardenCursor(self->base.viewScene);
  if (cursor == nullptr) {
    return;
  }
  IngameRemoteCameraReleaseCursorView(cursor, &cursor::cursorLocks_s::unknown_3792);
  avatar::avatarInst_s* fighterA = self->fighterA;
  if (fighterA != nullptr && self->fighterB != nullptr) {
    ml::mlVec posA = {};
    ml::mlVec posB = {};
    avatar::avatarPosGet(fighterA, &posA);
    avatar::avatarPosGet(self->fighterB, &posB);
    const ml::mlVec delta = posB - posA;
    posA += delta * 0.5f;
    cursor::cursorInstSetPosAndRot(cursor, &posA, nullptr, 0);
  }
  cursor::cursorInst_s* again = IngameRemoteCameraGardenCursor(self->base.viewScene);
  if (again == nullptr) {
    return;
  }
  cursor::cursorCameraResetDefaultCamera(IngameRemoteCameraCameraCursor(again)->camera, 0, 1);
}
DETIP_NATIVE(sub_8262FDA8, IngameRemoteCameraFight__DestroyAutoCameraView);

// IngameRemoteCameraFight::_MeLockCameraToFight(this): the garden cursor's pincam sent message 234 with the two
// fighters and the garden's bounds (-n, -n) to (n, n). The original reads through null for a garden without a cursor;
// natively nothing is sent.
void IngameRemoteCameraFight___MeLockCameraToFight(uiIngameRemoteCameraFight_s* self) {
  cursor::cursorInst_s* cursor = IngameRemoteCameraGardenCursor(self->base.viewScene);
  if (cursor == nullptr) {
    return;
  }
  avatar::avatarInst_s* pincam = IngameRemoteCameraCameraCursor(cursor)->camera->avatar;
  const float bound = IngameRemoteCameraGardenBound(&self->base);
  uiLockToFightMsg_s msg;
  obj::objMsgInit(&msg.head, kMsgLockToFight);
  msg.minX = -bound;
  msg.fighterA = self->fighterA;
  msg.minY = -bound;
  msg.fighterB = self->fighterB;
  msg.maxX = bound;
  msg.maxY = bound;
  pincam->objectInstance.func->message(&pincam->objectInstance, &msg.head);
}
DETIP_NATIVE(sub_8262FEE8, IngameRemoteCameraFight___MeLockCameraToFight);

// uiXuiIngameRemoteCameraFightRegisterClasses(): the fight view registered over XuiScene (destroyed by XuiShared's
// DestroyInstance), and the pincam's camera table copied from its asset ("remotecameraFightParams", whose native record
// is the table's own type) and the asset closed.
void uiXuiIngameRemoteCameraFightRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"IngameRemoteCameraFight", u"XuiScene", IngameRemoteCameraFight__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_remoteCameraFightClass},  // 0x82157CD8
  };
  RegisterClasses(classes);
  char aid[128];
  game::gameAssetRefGetAidString("remotecameraFightParams", aid);  // 0x82157D08
  const auto* params = static_cast<const entity::entityPincamCameraTuning_s*>(asset::assetManOpen(aid));
  *entity::entityPincamGetCameraTuning() = *params;
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
}
DETIP_NATIVE(sub_8262FFC0, uiXuiIngameRemoteCameraFightRegisterClasses);

}  // namespace detip::native::ui

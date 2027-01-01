// entity_scenecontrol_pinata_mateminigame, native: the pinata mate mini game scene controller's class, its XUI message
// helpers, the camera reset, the ui callbacks and the ui object lookups. Its life, the maze's load and the draw are in
// entity_scenecontrol_pinata_mateminigame/_inst.cpp, the play in _play.cpp and the state machine in _tick.cpp.

#include <cstdint>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

namespace mateminigame {

namespace {

// The bytes of an XUIMessage as the XUI calls take it.
constexpr uint32_t kXuiMessageSize = static_cast<uint32_t>(sizeof(xuiMessage_s));

// An XUIMessage cleared and set up for a message.
void InitMessage(xuiMessage_s* msg, uint32_t message) {
  *msg = xuiMessage_s{};
  msg->cbSize = kXuiMessageSize;
  msg->dwMessage = message;
}

// What every X__GetObjectFromHandle inlines: on the first call the class and its base class are looked up by name into
// their two statics, then the object of the handle. The original leaves its frame's slot as it was when the handle is
// not an object; natively that slot starts null.
void* ObjectOfClass(uint32_t handle, ui::uiXuiClass_s*& classStatic, ui::uiXuiClass_s*& baseClassStatic, const char16_t* className) {
  if (classStatic == nullptr) {
    classStatic = ui::uiXuiFindClass(className);
    baseClassStatic = ui::uiXuiFindClass(u"XuiScene");
  }
  void* object = nullptr;
  ui::uiXuiObjectFromHandle(handle, &object);
  return object;
}

}  // namespace

// XuiMessage(msg, message): an XUIMessage cleared and set up for `message` (its cbSize the struct's size, 20 bytes on
// the guest).
void XuiMessage(xuiMessage_s* msg, uint32_t message) {
  InitMessage(msg, message);
}
DETIP_NATIVE(sub_82290870, XuiMessage);

// XuiMessageInit2003(msg): an XUIMessage cleared and set up for message 2003.
void XuiMessageInit2003(xuiMessage_s* msg) {
  InitMessage(msg, 2003);
}
DETIP_NATIVE(sub_82368700, XuiMessageInit2003);

// meResetCamera(inst): the mini game's camera turned to the pitch of its settings, its position's y and z from the
// settings (x at zero), the bubble pointing at the maze's point again (followCamera cleared) and the yaw cleared.
void meResetCamera(Inst* inst) {
  const entitySceneControlPinataMateMiniGameSettings_s* settings = inst->play.settings;
  inst->play.followCamera = 0;
  const float pitch = settings->cameraPitch;
  ml::mlRot_s rot{pitch, 0.0f, 0.0f};
  inst->camera.pos = {0.0f, settings->cameraY, settings->cameraZ};
  cam::camVirtSetRotD(&inst->camera, &rot);
  inst->play.cameraYaw = 0.0f;
}
DETIP_NATIVE(sub_823EE4D8, meResetCamera);

// XuiMessageGetBounds(msg, data): an XM_GET_BOUNDS message (6) carrying data.
void XuiMessageGetBounds(xuiMessage_s* msg, void* data) {
  XuiMessageInit6(msg);
  ui::uiXuiMessageExtra8(msg, data);
}
DETIP_NATIVE(sub_823F19E0, XuiMessageGetBounds);

// XuiMessageInit6(msg): an XUIMessage cleared and set up for message 6.
void XuiMessageInit6(xuiMessage_s* msg) {
  InitMessage(msg, 6);
}
DETIP_NATIVE(sub_823F1A18, XuiMessageInit6);

// SpeechBubble__GetObjectFromHandle(handle): the SpeechBubble object of a handle (its class statics at 0x83D21698 and
// 0x83D21694 on the guest).
ui::SpeechBubble_s* SpeechBubble__GetObjectFromHandle(uint32_t handle) {
  static ui::uiXuiClass_s* xuiClass = nullptr;
  static ui::uiXuiClass_s* baseClass = nullptr;
  return static_cast<ui::SpeechBubble_s*>(ObjectOfClass(handle, xuiClass, baseClass, u"SpeechBubble"));
}
DETIP_NATIVE(sub_823F1A70, SpeechBubble__GetObjectFromHandle);

// meSpeechBubbleCallback(inst): the speech bubble is done.
void meSpeechBubbleCallback(Inst* inst) {
  inst->bubbleDone = 1;
}
DETIP_NATIVE(sub_823F28C0, meSpeechBubbleCallback);

// meEndMiniGameUi(inst): leaving the retry state (5) clears the line playing; an open ui is closed: the mini game's
// open flag and the screen blur cleared, the MateMiniGame scene shown again. Button 81 stops flashing.
void meEndMiniGameUi(Inst* inst) {
  if (static_cast<int32_t>(inst->state) == 5) {
    inst->gameEvent = 0xFFFFFFFFu;
  }
  if (inst->uiOpen != 0) {
    fx::effectScreenBlur* const blur = inst->blur;
    *ui::uiGetMiniGameOpen() = 0;
    if (blur != nullptr) {
      fx::effectScreenBlurRelease(blur);
      ui::uiMateMiniGame_s* const scene = inst->play.ui;
      inst->blur = nullptr;
      if (scene != nullptr) {
        ui::MateMiniGame__MeShowAll(scene);
      }
    }
    inst->uiOpen = 0;
  }
  ui::uiGameFlashButtonStop(81);
}
DETIP_NATIVE(sub_823F28D0, meEndMiniGameUi);

// MateMiniGame__GetObjectFromHandle(handle): the MateMiniGame object of a handle (its class statics at 0x83D21550 and
// 0x83D2154C on the guest).
ui::uiMateMiniGame_s* MateMiniGame__GetObjectFromHandle(uint32_t handle) {
  static ui::uiXuiClass_s* xuiClass = nullptr;
  static ui::uiXuiClass_s* baseClass = nullptr;
  return static_cast<ui::uiMateMiniGame_s*>(ObjectOfClass(handle, xuiClass, baseClass, u"MateMiniGame"));
}
DETIP_NATIVE(sub_823F2960, MateMiniGame__GetObjectFromHandle);

// meGetSize(sizeInfo): an instance and its parameters (2552 and 280 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, entitySceneControlPinataMateMiniGameParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823F29D8, meGetSize);

// XuiMessageGetBoundsSized(msg, data): an XM_GET_BOUNDS message (6) carrying 8 bytes of data (two floats).
void XuiMessageGetBoundsSized(xuiMessage_s* msg, void* data) {
  XuiMessage(msg, 6);
  ui::uiXuiMessageExtra(msg, data, 8);
}
DETIP_NATIVE(sub_825BF1D0, XuiMessageGetBoundsSized);

// XuiElementIsShown(element): whether the element is shown, asked with an XM_GET_SHOWSTATE message (17) carrying the
// 4 byte answer (the original's XuiMessageGetShowstate).
uint32_t XuiElementIsShown(uint32_t element) {
  constexpr uint32_t kXmGetShowstate = 17;
  uint32_t shown = 0;
  xuiMessage_s msg;
  XuiMessage(&msg, kXmGetShowstate);
  ui::uiXuiMessageExtra(&msg, &shown, sizeof(shown));
  ui::uiXuiSendMessage(element, &msg);
  return shown;
}
DETIP_NATIVE(sub_825BF208, XuiElementIsShown);

// XuiMessageInit2012(msg): an XUIMessage cleared and set up for message 2012.
void XuiMessageInit2012(xuiMessage_s* msg) {
  InitMessage(msg, 2012);
}
DETIP_NATIVE(sub_82605E40, XuiMessageInit2012);

// The two callbacks as the character lines hold them: the controller as their context.
void SpeechBubbleCallback(void* inst) {
  meSpeechBubbleCallback(static_cast<Inst*>(inst));
}

void EndMiniGameUi(void* inst) {
  meEndMiniGameUi(static_cast<Inst*>(inst));
}

void DrawSceneSlot(scene::sceneControlObjInst_s* inst, const scene::sceneObjDrawParams_s* params) {
  entitySceneControlPinataMateMiniGame_meInstDrawScene(reinterpret_cast<Inst*>(inst), params);
}

}  // namespace mateminigame

// entitySceneControlPinataMateMiniGameClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own: its size, construction, destruction, messages and tick, and the scene pass at
// +0xBC, its scene draw. The scene module types that slot as a tick; the mini game's takes the pass's view as well, so
// it goes in as the two argument function it is and the scene pass has to hand it the view.
obj::objFunc_s* entitySceneControlPinataMateMiniGameClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = mateminigame::meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<mateminigame::entitySceneControlPinataMateMiniGame_meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<mateminigame::entitySceneControlPinataMateMiniGame_meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<mateminigame::entitySceneControlPinataMateMiniGame_meInstMessage>;
    funcs.tick = TickSlot<mateminigame::meInstTick>;
    funcs.unknown_BC = reinterpret_cast<scene::sceneControlObjTickFunc>(reinterpret_cast<void (*)()>(mateminigame::DrawSceneSlot));
  });
}
DETIP_NATIVE(sub_823F29F0, entitySceneControlPinataMateMiniGameClassFuncGet);

// The getter handed to the class table (native only).
void entitySceneControlPinataMateMiniGameInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataMateMiniGame, entitySceneControlPinataMateMiniGameClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol

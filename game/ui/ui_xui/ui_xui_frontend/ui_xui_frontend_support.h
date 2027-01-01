#pragma once

// ui_xui_frontend, native: what the front end's scene files share (stage 1 ui_xui_support_xui1.h and the patterns the
// compiler inlines into every front end scene): the game messages they read, the scene going back to the scene it
// nests in, the active user's pad message, the button menus the full screen scenes hide, and a scene's vtable built
// from XuiClass_Scene_Pinata's. Native only.

#include <cstdint>

#include "core/native_alloc.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_frontend.h"
#include "game/ui/ui_xui/ui_xui_frontend_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"

namespace detip::native::ui {

// The game messages the front end scenes read (objMsg_e).
inline constexpr uint32_t kFrontendMsgPress = 135;        // a press; its byte at +4 set for the first one
inline constexpr uint32_t kFrontendMsgShown = 138;        // the scene shown again
inline constexpr uint32_t kFrontendMsgPad = 245;          // a pad message; its word at +4
inline constexpr uint32_t kFrontendMsgUserPads = 246;     // the pads of users changed; a mask of users at +4
inline constexpr uint32_t kFrontendMsgSignInA = 251;      // a sign in change
inline constexpr uint32_t kFrontendMsgSignInB = 252;
inline constexpr uint32_t kFrontendMsgAction = 295;       // an action (support::supportPinataMsgAction_s)

// The actions (abilities) the front end scenes answer.
inline constexpr uint32_t kFrontendActionSearchAgain = 79;
inline constexpr uint32_t kFrontendActionSelect = 80;
inline constexpr uint32_t kFrontendActionBack = 81;
inline constexpr uint32_t kFrontendActionExit = 82;
inline constexpr uint32_t kFrontendActionQos = 194;
inline constexpr uint32_t kFrontendActionGamerCard = 206;
inline constexpr uint32_t kFrontendActionNone = 220;     // what an action message without an action reads as

// The pad key codes the scenes test.
inline constexpr uint32_t kFrontendKeyA = 22528;             // VK_PAD_A
inline constexpr uint32_t kFrontendKeyStart = 22548;         // VK_PAD_START
inline constexpr uint32_t kFrontendKeyShoulderLeft = 22560;  // VK_PAD_LSHOULDER
inline constexpr uint32_t kFrontendKeyShoulderRight = 22561;

struct uiFrontendMsgPress_s {  // 135
  obj::objMsg_s head;
  uint8_t first;  // +4
};

struct uiFrontendMsgWord_s {  // 245, 246
  obj::objMsg_s head;
  uint32_t value;  // +4
};

// The action of an action message (295): its id, kFrontendActionNone without one.
inline uint32_t FrontendActionOf(const obj::objMsg_s* msg) {
  const auto* action = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
  return action->action != nullptr ? action->action->action : kFrontendActionNone;
}

// Whether an action message carries an action at all.
inline bool FrontendHasAction(const obj::objMsg_s* msg) {
  return reinterpret_cast<const support::supportPinataMsgAction_s*>(msg)->action != nullptr;
}

// The action message answered handled (its +12).
inline void FrontendAnswerAction(obj::objMsg_s* msg) {
  reinterpret_cast<support::supportPinataMsgAction_s*>(msg)->answer = 1;
}

// Whether the signed in user's bit is set in a users mask (246's): the shift is the user's low six bits, so users 32
// and up have no bit.
inline bool FrontendUserInMask(uint32_t mask) {
  const uint32_t shift = uiSystemInstGetUserIndex() & 63;
  const uint32_t bit = shift < 32 ? 1u << shift : 0u;
  return (bit & mask) != 0;
}

// The XUI handle limits a scene's nested scene id is checked against: -1 is none, 0xEEEEEEEE a freed one, and ids
// from 0x00960000 up are not scene ids.
inline constexpr uint32_t kFrontendFreedHandle = 0xEEEEEEEEu;
inline constexpr uint32_t kFrontendHandleLimit = 0x00960000u;

inline bool FrontendIsSceneId(uint32_t id) {
  return static_cast<int32_t>(id) != -1 && id != kFrontendFreedHandle && (id & 0xFFFF0000u) < kFrontendHandleLimit;
}

// The scene goes back to the scene it nests in (a real id), or closes without one. (NavigateBackToScene's third
// argument, 0, has no counterpart in the native call.)
inline void FrontendBackOrClose(uiXuiScene_s* scene) {
  const uint32_t nested = scene->childScene;
  if (FrontendIsSceneId(nested)) {
    XuiClass_Scene__NavigateBackToScene(scene, nested);
  } else {
    XuiClass_Scene__Close(scene);
  }
}

// The three button menus the full screen scenes hide, shown or hidden. (Stage 1 passes uiGameShowButtonMenu a third
// argument, 1, which the native function does not take.)
inline void FrontendShowButtonMenus(uint32_t show) {
  uiGameShowButtonMenu(136, show);
  uiGameShowButtonMenu(126, show);
  uiGameShowButtonMenu(125, show);
}

// A scene class's vtable: a copy of XuiClass_Scene_Pinata's (or a larger table starting with one), whose slots the
// class then overrides.
template <typename Funcs>
Funcs* FrontendNewFuncs() {
  Funcs* funcs = New<Funcs>();
  *reinterpret_cast<uiXuiSceneFuncs_s*>(funcs) = *XuiClass_Scene_PinataGetFuncs();
  return funcs;
}

// The button object of a handle: the button class looked up on the first call, then the handle's object (null when it
// has none; stage 1 reads whatever its frame slot held).
inline uiXuiButton_s* FrontendButtonObject(uiXuiHandle handle) {
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<uiXuiButton_s*>(object);
}

// The shared do nothing slot of the guest's tables (IngameAlertCharacter__Null, 0x825CE718), as the title screen's
// completion slot.
inline uint32_t FrontendSlotZero([[maybe_unused]] uiTitleScreen_s* self) {
  return 0;
}

}  // namespace detip::native::ui

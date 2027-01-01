// ui_xui_frontend_pressstart, native: PressStart (scene 90), the front end's press start scene (a TitleScreen with a
// press A button and the extras button), and the title screen's message map.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 90;
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr int32_t kTagExtras = 6;          // the pinata tag whose use takes the extras button away
constexpr uint32_t kRegionAll = 255;       // XGetGameRegion's answer for a build of every region
constexpr uint32_t kNotifyComplete = 1;    // what the front end is told when the title screen completes

// The ui game's can do counts the press start scene holds while it is open (the words of the set in use).
constexpr uint32_t kCanDoFirst = 164;
constexpr uint32_t kCanDoSecond = 244;

// The press animation's keyframes (the button's from and to) and its key state's mode.
constexpr uint32_t kPressFrom = 2;
constexpr uint32_t kPressTo = 3;
constexpr uint32_t kKeyCodeCount = 56;

// The button object of the press start button.
uiXuiButton_s* PressButtonObject(uiPressStart_s* self) {
  return FrontendButtonObject(self->title.button);
}

// The can do sets in use, 0 or 1: their count at `offset`; null for any other set.
int32_t* CanDoCount(uint32_t offset) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return nullptr;
  }
  return uiGameCanDoGetCount(set, offset);
}

}  // namespace

// vtbl_PressStart (0x8214C310): the title screen's with the press start's init, destroy, press, key up (the pressing)
// and completion; its tick, open show and game message handler stay the title screen's.
const uiTitleScreenFuncs_s* PressStartGetFuncs() {
  static const uiTitleScreenFuncs_s* const table = [] {
    uiTitleScreenFuncs_s* funcs = New<uiTitleScreenFuncs_s>();
    *funcs = *TitleScreenGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return PressStart__OnInit(SceneAs<uiPressStart_s>(scene), static_cast<const uiPressStartInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { PressStart__OnDestroy(SceneAs<uiPressStart_s>(scene)); };
    funcs->scene.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t user) { return PressStart__OnPress(SceneAs<uiPressStart_s>(scene), object, key, user); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, [[maybe_unused]] uint32_t key, [[maybe_unused]] uint32_t user) { return PressStart__OnPressing(SceneAs<uiPressStart_s>(scene), object); };
    funcs->onComplete = +[](uiTitleScreen_s* title) { return PressStart__OnComplete(reinterpret_cast<uiPressStart_s*>(title)); };
    return funcs;
  }();
  return table;
}

// TitleScreen::DispatchMessageMap(this, msg): a key press restarts the idle time and is taken (kXuiOk); everything else
// goes to the scene's map.
int32_t TitleScreen__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmKeyDown) {
    static_cast<uiTitleScreen_s*>(self)->idle = AttractSequenceGetParams()->idleTime;
    return kXuiOk;
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_825C8098, TitleScreen__DispatchMessageMap);

// PressStart::CreateInstance(hObj, out): a new press start scene (scene 90): the title screen's fields set under the
// title screen's vtable, then the press start's. kXuiOk, or kXuiOutOfMemory.
int32_t PressStart__CreateInstance(uiXuiHandle object, void** out) {
  uiPressStart_s* scene = AllocInstance<uiPressStart_s>(out);
  if (scene == nullptr) {
    return kXuiOutOfMemory;
  }
  uiTitleScreen_s* title = &scene->title;
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&title->base, static_cast<int32_t>(kSceneId));
  title->base.scene.vtable = &TitleScreenGetFuncs()->scene;
  title->button = 0;
  title->mode = kTitleModeNone;
  title->idle = AttractSequenceGetParams()->idleTime;
  title->attractScene = kNoHandle;
  title->unknown_1E8 = kNoHandle;
  title->pressed = 0;
  title->base.scene.vtable = &PressStartGetFuncs()->scene;
  scene->pressButton = 0;
  scene->extrasButton = 0;
  title->base.scene.handle = object;
  *out = scene;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C80C8, PressStart__CreateInstance);

// PressStart::OnDestroy(this): in can do sets 0 and 1 the set's two counts the scene held drop (not below 0).
void PressStart__OnDestroy([[maybe_unused]] uiPressStart_s* self) {
  for (const uint32_t offset : {kCanDoFirst, kCanDoSecond}) {
    int32_t* count = CanDoCount(offset);
    if (count == nullptr) {
      return;
    }
    if (*count > 0) {
      --*count;
    }
  }
}
DETIP_NATIVE(sub_825C8308, PressStart__OnDestroy);

// PressStart::OnPressing(this, hObj): holding the press A button shows the press start button pressed: its press key's
// state set pressed, released and refused with the hold time, the keyframed press animation and the press effect
// played. Returns 1.
uint32_t PressStart__OnPressing(uiPressStart_s* self, uiXuiHandle object) {
  if (object != self->pressButton) {
    return 1;
  }
  uiXuiButton_s* button = PressButtonObject(self);
  const uint32_t code = button->pressKey - kFrontendKeyA;
  const int32_t index = code < kKeyCodeCount ? XuiClass_Button_c___MeMapKeyCodeToStateIndex(code) : -1;
  // Stage 1 writes the state at index -1 (the 16 bytes before the states) for a key without one; natively no state is
  // written then.
  if (index >= 0) {
    uiXuiButtonState_s& state = button->states[index];
    state.mode = kXuiButtonPressed;
    state.released = 1;
    state.refused = 1;
    state.time = button->holdTime;
  }
  button->playsAnims = 1;
  XuiClass_Button_c___MePlayKeyframedAnim(button, kPressFrom, kPressTo, 0);
  XuiClass_Button_c___MePlayPressEffect(button);
  return 1;
}
DETIP_NATIVE(sub_825C8360, PressStart__OnPressing);

// PressStart::OnPress(this, hObj, key, user): the press A button presses the press start button with start; the extras
// button (while tag 6 is not usable) quits to the launcher. Then the title screen's press.
uint32_t PressStart__OnPress(uiPressStart_s* self, uiXuiHandle object, uint32_t key, uint32_t user) {
  if (object == self->pressButton) {
    PressButtonObject(self);
    return TitleScreen__OnPress(&self->title, self->title.button, kFrontendKeyStart, user);
  }
  if (object == self->extrasButton && support::supportPinataTagIsUsable(kTagExtras) == 0) {
    PressButtonObject(self);
    app::mainQuitToLauncher();
  }
  return TitleScreen__OnPress(&self->title, object, key, user);
}
DETIP_NATIVE(sub_825C8410, PressStart__OnPress);

// PressStart::OnComplete(this): the front end told the press start is done (1). Returns 1.
uint32_t PressStart__OnComplete(uiPressStart_s* self) {
  entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(self->control, kNotifyComplete);
  return 1;
}
DETIP_NATIVE(sub_825C84B8, PressStart__OnComplete);

// PressStart::OnInit(this, init): the three buttons found and the front end control kept; the press start button
// labelled from its text and pressed by start; the extras button labelled (disabled and hidden once tag 6 is usable);
// the legal text set and the ESRB text set (hidden in a build for one region); and in can do sets 0 and 1 the set's two
// counts raised. Returns 1.
uint32_t PressStart__OnInit(uiPressStart_s* self, const uiPressStartInit_s* init) {
  uiXuiScenePinata_s* base = &self->title.base;
  const uiXuiHandle handle = base->scene.handle;
  uiXuiElementGetChildById(handle, u"button_PressStart", &self->title.button);  // 0x8214C294
  uiXuiElementGetChildById(handle, u"button_PressA", &self->pressButton);       // 0x8214C2B8
  uiXuiElementGetChildById(handle, u"button_PressBack", &self->extrasButton);   // 0x8214C2D4
  self->control = init->control;
  uiXuiButton_s* button = PressButtonObject(self);
  char16_t* text = uiTextBuffer();
  XuiClass_Scene_Pinata__GetTextForElement(base, text, kUiTextBufferSize, &self->title.button, nullptr);
  uiSetText(self->title.button, text);
  XuiClass_Button_c__SetPressKey(button, kFrontendKeyStart);
  if (support::supportPinataTagIsUsable(kTagExtras) == 0) {
    XuiClass_Scene_Pinata__SetElementLocTextControl(base, &self->extrasButton, nullptr);
  } else {
    uiXuiControlSetEnable(self->extrasButton, 0);
    XuiElementSetShow(self->extrasButton, 0);
  }
  XuiClass_Scene_Pinata__SetElementLocTextById(base, u"legal", nullptr);  // 0x8214C2F8
  if (platform::GetGameRegion() != kRegionAll) {
    uiXuiHandle esrb = 0;
    uiXuiElementGetChildById(handle, u"esrb", &esrb);  // 0x8214C304
    XuiElementSetShow(esrb, 0);
  } else {
    XuiClass_Scene_Pinata__SetElementLocTextById(base, u"esrb", nullptr);
  }
  for (const uint32_t offset : {kCanDoFirst, kCanDoSecond}) {
    int32_t* count = CanDoCount(offset);
    if (count == nullptr) {
      break;
    }
    ++*count;
  }
  return 1;
}
DETIP_NATIVE(sub_825C8178, PressStart__OnInit);

}  // namespace detip::native::ui

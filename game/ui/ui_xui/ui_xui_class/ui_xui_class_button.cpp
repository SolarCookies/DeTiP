// ui_xui_class_button, native: XuiClass_Button_c, the game's button: a press key (or any key with AcceptAllInput), 32
// key states with their press and hold handling, keyframed press animations and the press effect sound.

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_sfx.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "ml/ml_spline.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kAnyUser = 255;
constexpr uint32_t kUserCount = 4;
constexpr uint32_t kKeyCodeCount = 56;          // the codes from VK_PAD_A a state can stand for
constexpr uint32_t kNoKey = 0xFFFFFFFFu;        // the key code of a state index past the 32
constexpr uint32_t kMsgReleaseHolds = 242;      // the game message that lets every held state go
constexpr int32_t kSceneSlotStateBusy = 20;     // a scene slot in this state blocks presses
constexpr uint32_t kSceneSlotCount = 5;         // the app's scene slots
constexpr uint32_t kEffectKeys = 10;            // the keys of each press effect curve
constexpr float kPressVolume = std::bit_cast<float>(0x3F333333u);  // 0.7f at 0x8204E438
constexpr float kNaN = std::bit_cast<float>(0x7FC00000u);          // the effect time while no effect runs
constexpr uint32_t kExponentMask = 0x7F800000u;

// The ten named frames of the button's visual (0x82BDC0A0), in keyframe order: the press (2, 3), hold (4, 5), release
// (6, 7) and flash (8, 9) ranges after the normal one.
constexpr const char16_t* kKeyframeNames[kXuiButtonKeyframeCount] = {
    u"Normal", u"EndNormal", u"Rare_PressButton", u"Rare_EndPressButton", u"Rare_HoldButton", u"Rare_EndHoldButton", u"Rare_ReleaseButton", u"Rare_EndReleaseButton", u"Rare_FlashButton", u"Rare_EndFlashButton",
};

// The select cue the press effect plays (0x82127CAC), copied into a 128 byte cue id.
constexpr char kCueSelectItem[] = "XACT_CUE_MENUTOOLS_SELECTITEM";
constexpr uint32_t kCueIdSize = 128;

// The button class and its base, looked up by the first _MeEnsureXuiClass_Button_c (0x83A5506C, 0x82C54BF4).
uiXuiClass_s* g_buttonClass = nullptr;
uiXuiClass_s* g_buttonBaseClass = nullptr;

// The button each user is pressing (0x83DBD500: four users, then at +16 the one of the any user). Only the button reads
// and writes it.
uiXuiButton_s* g_pressedButtons[kUserCount + 1] = {};

// The key state of index -1, which a key without a state gives. The original reads and writes it 16 bytes before the
// first state (the heap block's header and the button's own vtable and handle); natively it is this one state, idle
// for no mode (0), so the tests that read it behave as the guest's on a header that holds no mode.
uiXuiButtonState_s g_noState = {};

uiXuiButtonState_s* State(uiXuiButton_s* self, int32_t index) {
  if (index < 0) {
    return &g_noState;
  }
  return &self->states[index];
}

// _MeMapKeyCodeToStateIndex as every caller inlines its range check: -1 for a key outside the 56 codes.
int32_t StateIndexOfKey(uint32_t key) {
  const uint32_t code = key - kXuiButtonKeyA;
  if (code >= kKeyCodeCount) {
    return -1;
  }
  return XuiClass_Button_c___MeMapKeyCodeToStateIndex(code);
}

// The key code of state `index`, -1 past the 32 states.
uint32_t KeyOfState(uint32_t index) {
  return index < kXuiButtonStateCount ? XuiClass_Button_c___MeMapStateIndexToKeyCode(index) : kNoKey;
}

// The button pressed by `user` (users 0 to 3; any other value reads the any user's entry).
uiXuiButton_s* PressedButton(int32_t user) {
  if (user >= 0 && user < static_cast<int32_t>(kUserCount)) {
    return g_pressedButtons[user];
  }
  return g_pressedButtons[kUserCount];
}

// The entry the original stores a user's press in: the any user's for 255, else the user's. The original stores past
// the table for a user above 3 other than 255; no button has one, and natively there is no entry (null).
uiXuiButton_s** PressedSlot(int32_t user) {
  if (user == static_cast<int32_t>(kAnyUser)) {
    return &g_pressedButtons[kUserCount];
  }
  if (user >= 0 && user < static_cast<int32_t>(kUserCount)) {
    return &g_pressedButtons[user];
  }
  return nullptr;
}

// The button's user entry let go when it holds the button and the button does not keep its press.
void ReleasePressedButton(const uiXuiButton_s* self, int32_t user, const uiXuiButton_s* pressed) {
  if (pressed == self && self->keepPress == 0) {
    uiXuiButton_s** slot = PressedSlot(user);
    if (slot != nullptr) {
      *slot = nullptr;
    }
  }
}

// The scene object the button sits in: its parent's object, with the scene class ensured. The original reads a stale
// frame slot when the lookup fails; natively that is null.
uiXuiScene_s* ParentScene(const uiXuiButton_s* self) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(self->impl.handle, &parent);
  return XuiClass_Scene__GetObjectFromHandle(parent);
}

// The scene's slots +0x40 and +0x44 (a hold starts, a hold ends) take a control's (control, key, user) as +0x48 does,
// although ui_xui_types.h types them as answers of the scene alone; scenes store their hold handlers there cast
// (ui_xui_ingame_competition_lobby.cpp), and the base's ReturnOne ignores the arguments.
using SceneSlotFunc = uiXuiSceneButtonFunc (*)(const uiXuiSceneFuncs_s* funcs);
uiXuiSceneButtonFunc HoldStartSlot(const uiXuiSceneFuncs_s* funcs) {
  return reinterpret_cast<uiXuiSceneButtonFunc>(reinterpret_cast<void (*)()>(funcs->slot40.get()));
}
uiXuiSceneButtonFunc HoldEndSlot(const uiXuiSceneFuncs_s* funcs) {
  return reinterpret_cast<uiXuiSceneButtonFunc>(reinterpret_cast<void (*)()>(funcs->slot44.get()));
}
uiXuiSceneButtonFunc PressSlot(const uiXuiSceneFuncs_s* funcs) {
  return funcs->onNotifyPress.get();
}

// The handle of an element handle as an element of the element class, the inlined pattern of the CXuiElement wrappers:
// 0 when the handle is null, the class is not known, the cast fails or the handle has no object.
uiXuiHandle ElementOfHandle(uiXuiHandle handle) {
  const uiXuiClass_s* elementClass = uiXuiElementClass();
  if (handle == 0 || elementClass == nullptr) {
    return 0;
  }
  const uiXuiHandle cast = uiXuiDynamicCast(handle, elementClass);
  if (cast == 0) {
    return 0;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(cast, &object) < 0 || object == nullptr) {
    return 0;
  }
  return cast;
}

// CXuiElement::SetOpacity(element, opacity) (0x82290758, not decompiled in stage 1): the element's opacity set. 0, or
// kXuiNoElement without an element.
int32_t ElementSetOpacity(const uiXuiHandle* element, float opacity) {
  const uiXuiHandle object = ElementOfHandle(*element);
  if (object == 0) {
    return kXuiNoElement;
  }
  uiXuiElementSetOpacity(object, opacity);
  return kXuiOk;
}

// CXuiElement::PlayTimeline(element, start, initial, end, loop, recurse) (0x822907E0, not decompiled in stage 1): the
// element's timeline played. Its result, or kXuiNoElement without an element.
int32_t ElementPlayTimeline(const uiXuiHandle* element, int32_t start, int32_t initial, int32_t end, uint32_t loop, uint32_t recurse) {
  const uiXuiHandle object = ElementOfHandle(*element);
  if (object == 0) {
    return kXuiNoElement;
  }
  return uiXuiElementPlayTimeline(object, start, initial, end, loop, recurse);
}

// The integer property `name` of the button's element: its id, then its value read into `value` (the original builds a
// cleared integer value, copies it into `value`, clears the first and reads into the copy). `value` keeps what was read.
uint32_t IntegerProperty(const uiXuiButton_s* self, const char16_t* name, uiXuiPropValue_s* value) {
  uint32_t id = 0;
  uiXuiObjectGetPropertyId(self->impl.handle, name, &id);
  uiXuiPropValue_s scratch = {};
  scratch.type = kXuiPropTypeInteger;
  scratch.value = 0;
  *value = scratch;
  uiXuiPropValueClear(&scratch);
  uiXuiObjectGetProperty(self->impl.handle, id, 0, value);
  return value->value;
}

}  // namespace

uiXuiClass_s* XuiClass_Button_cClass() {
  return g_buttonClass;
}

void uiXuiButtonSetUser(uiXuiButton_s* button, uint32_t user) {
  button->user = user;
}

void uiXuiButtonSetUsesUser(uiXuiButton_s* button, uint32_t usesUser) {
  button->userKnown = usesUser;
}

void uiXuiButtonSetRepeats(uiXuiButton_s* button, uint32_t repeats) {
  button->holdable = repeats;
}

// XuiClass_Button_c::_MeEnsureXuiClass_Button_c(): the button class and its base looked up by name on the first call.
void XuiClass_Button_c___MeEnsureXuiClass_Button_c() {
  if (g_buttonClass == nullptr) {
    g_buttonClass = uiXuiFindClass(u"XuiClass_Button_c");
    g_buttonBaseClass = uiXuiFindClass(u"XuiButton");
  }
}
DETIP_NATIVE(sub_8228EC98, XuiClass_Button_c___MeEnsureXuiClass_Button_c);

// XuiClass_Button_c::DispatchMessageMap(this, msg): XM_INIT, the source image query (one of the three image paths for
// indices 1 to 3), the game's tick, key down and key up, and its game message 242, which releases every held state
// (all 32 with AcceptAllInput, else the press key's). S_OK for what it does not handle.
int32_t XuiClass_Button_c__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiButton_s* self = static_cast<uiXuiButton_s*>(instance);
  uiXuiGameMessage_s* game = reinterpret_cast<uiXuiGameMessage_s*>(msg);
  switch (msg->id) {
    case kXmInit:
      return XuiClass_Button_c__MeOnInit(self, static_cast<const uiXuiInit_s*>(msg->data.get()), &msg->handled);
    case kXmGetSourceImage: {
      uiXuiSourceData_s* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
      const int32_t index = data->index;
      if (index > 0 && index <= static_cast<int32_t>(kXuiButtonImagePathCount)) {
        data->image = self->imagePaths[index - 1];
        msg->handled = 1;
      }
      return kXuiOk;
    }
    case kXuiGameTick:
      return XuiClass_Button_c___MeOnGhouliesTick(self, game, &msg->handled);
    case kXuiGameKeyDown:
      return XuiClass_Button_c___MeOnGhouliesKeyDown(self, game, &msg->handled);
    case kXuiGameKeyUp:
      return XuiClass_Button_c___MeOnGhouliesKeyUp(self, game, &msg->handled);
    case kXuiGameMessage: {
      if (game->gameMsg->id != kMsgReleaseHolds) {
        return kXuiOk;
      }
      int32_t first = 0;
      int32_t end = static_cast<int32_t>(kXuiButtonStateCount);
      if (self->acceptAllInput == 0) {
        first = StateIndexOfKey(self->pressKey);
        end = first + 1;
      }
      for (int32_t index = first; index < end; ++index) {
        uiXuiButtonState_s* state = State(self, index);
        if (state->mode == kXuiButtonHeld) {
          XuiClass_Button_c___MeDoHeldReleaseStuff(self, state, static_cast<uint32_t>(index), 1);
        }
      }
      return kXuiOk;
    }
    default:
      return kXuiOk;
  }
}
DETIP_NATIVE(sub_8228ECF0, XuiClass_Button_c__DispatchMessageMap);

// XuiClass_Button_c::vector_deleting_dtor(this, flags): the button destroyed, and freed when bit 0 of flags is set.
// Returns this.
void* XuiClass_Button_c__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiButton_s* self = static_cast<uiXuiButton_s*>(instance);
  XuiClass_Button_c__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8228EE80, XuiClass_Button_c__vector_deleting_dtor);

// XuiClass_Button_c::dtor(this): the button's user entry let go and its three image paths freed.
void XuiClass_Button_c__dtor(uiXuiButton_s* self) {
  const int32_t user = static_cast<int32_t>(self->user);
  self->impl.vtable = &XuiClass_Button_cGetFuncs()->impl;
  ReleasePressedButton(self, user, PressedButton(user));
  for (Ptr<const char16_t>& path : self->imagePaths) {
    const char16_t* memory = path;
    if (memory != nullptr) {
      uiXuiMemFree(memory);
    }
    path = nullptr;
  }
}
DETIP_NATIVE(sub_8228EED8, XuiClass_Button_c__dtor);

// XuiClass_Button_c::SetPressKey(this, key): a new press key (the two alternate A and B codes map to A and B). Every
// state of the old key (all 32 with AcceptAllInput) goes idle; a state the scene took is cancelled with the scene and
// lets the button's user entry go.
void XuiClass_Button_c__SetPressKey(uiXuiButton_s* self, uint32_t key) {
  uint32_t newKey = key;
  if (key == kXuiButtonKeyAltA) {
    newKey = kXuiButtonKeyA;
  } else if (key == kXuiButtonKeyAltB) {
    newKey = kXuiButtonKeyB;
  }
  if (newKey == self->pressKey) {
    return;
  }
  XuiClass_Button_c___MeFindKeyframes(self);
  int32_t first = 0;
  int32_t end = static_cast<int32_t>(kXuiButtonStateCount);
  if (self->acceptAllInput == 0) {
    first = StateIndexOfKey(self->pressKey);
    end = first + 1;
  }
  for (int32_t index = first; index < end; ++index) {
    uiXuiButtonState_s* state = State(self, index);
    if (state->mode == kXuiButtonIdle) {
      continue;
    }
    const uint32_t refused = state->refused;
    state->mode = kXuiButtonIdle;
    state->released = 0;
    if (refused != 0) {
      continue;
    }
    uiXuiScene_s* scene = ParentScene(self);
    const uint32_t code = KeyOfState(static_cast<uint32_t>(index));
    XuiClass_Scene___MeOnNotifyKeyCancel(scene, self->impl.handle, code, self->pressUser);
    const int32_t user = static_cast<int32_t>(self->user);
    ReleasePressedButton(self, user, PressedButton(user));
  }
  self->pressKey = newKey;
}
DETIP_NATIVE(sub_8228EF90, XuiClass_Button_c__SetPressKey);

// XuiClass_Button_c::MeOnInit(this, data, handled): the PressKey, AcceptAllInput and UnfocusedInput properties read,
// no flash, effect or effect time, and the user taken from the parent scene when not known yet. S_OK.
int32_t XuiClass_Button_c__MeOnInit(uiXuiButton_s* self, [[maybe_unused]] const uiXuiInit_s* init, [[maybe_unused]] uint32_t* handled) {
  uiXuiPropValue_s value = {};
  XuiClass_Button_c__SetPressKey(self, IntegerProperty(self, u"PressKey", &value));
  self->acceptAllInput = IntegerProperty(self, u"AcceptAllInput", &value);
  const uint32_t unfocused = IntegerProperty(self, u"UnfocusedInput", &value);
  const uint32_t userKnown = self->userKnown;
  self->flash = 0;
  self->effect = 0;
  self->effectTime = kNaN;
  self->unfocusedInput = unfocused;
  if (userKnown == 0) {
    const uiXuiScene_s* scene = ParentScene(self);
    self->userKnown = 1;
    self->user = scene->user;
  }
  uiXuiPropValueClear(&value);
  return kXuiOk;
}
DETIP_NATIVE(sub_8228F118, XuiClass_Button_c__MeOnInit);

// XuiClass_Button_c's image path getter (IDA: XuiClass_Button_c__GetObjectFromHandle)(id, hObj, value): the image path
// of property `id` (0 to 2) of the element's button into the value. The original answers the string setter's result;
// the UI's setter answers nothing, so natively S_OK.
int32_t XuiClass_Button_c__GetImagePath(uint32_t id, uiXuiHandle object, uiXuiPropValue_s* value) {
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* instance = nullptr;
  uiXuiObjectFromHandle(object, &instance);
  const uiXuiButton_s* button = static_cast<const uiXuiButton_s*>(instance);
  uiXuiPropValueSetString(value, button->imagePaths[id]);
  return kXuiOk;
}
DETIP_NATIVE(sub_8228F2C8, XuiClass_Button_c__GetImagePath);

// XuiClass_Button_c::_MeSetImagePath(id, hObj, value): the image path of property `id` of the element's button set
// to the value's string, which the button keeps (its destructor frees it). S_OK.
int32_t XuiClass_Button_c___MeSetImagePath(uint32_t id, uiXuiHandle object, const uiXuiPropValue_s* value) {
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* instance = nullptr;
  uiXuiObjectFromHandle(object, &instance);
  uiXuiButton_s* button = static_cast<uiXuiButton_s*>(instance);
  button->imagePaths[id] = value->text;
  return kXuiOk;
}
DETIP_NATIVE(sub_8228F310, XuiClass_Button_c___MeSetImagePath);

// XuiClass_Button_c::_MeDoPress(this, key, user, refused): the key's state pressed (refused as given, no release,
// time 0), the press animation played and the scene told (+0x0C asks whether it takes the key, +0x50 performs the
// press; a scene that does not take it refuses it). 1 when the press key changed meanwhile, else whether the scene took
// the press; a press the scene took makes the button its user's pressed one (unless it keeps its press) and plays the
// press effect.
uint32_t XuiClass_Button_c___MeDoPress(uiXuiButton_s* self, uint32_t key, uint32_t user, uint32_t refused) {
  uiXuiButtonState_s* state = State(self, StateIndexOfKey(key));
  state->refused = refused;
  state->time = 0.0f;
  state->mode = kXuiButtonPressed;
  state->released = 0;
  self->pressUser = user;
  self->playsAnims = (state->refused == 0 && self->acceptAllInput == 0) ? 1u : 0u;
  XuiClass_Button_c___MePlayKeyframedAnim(self, 2, 3, 0);
  if (state->refused != 0) {
    return 0;
  }
  uiXuiScene_s* scene = ParentScene(self);
  const uint32_t pressUser = self->pressUser;
  const uiXuiHandle handle = self->impl.handle;
  const uint32_t pressKey = self->pressKey;
  uint32_t result = 1;
  if (scene->vtable->canHandleButton(scene, handle, key, pressUser) != 0) {
    result = scene->vtable->onNotifyKeyUp(scene, handle, key, pressUser);
  }
  const uint32_t unhandled = result == 0 ? 1u : 0u;
  state->refused = unhandled;
  if (pressKey != self->pressKey) {
    return 1;
  }
  if (unhandled == 0) {
    if (self->keepPress == 0) {
      uiXuiButton_s** slot = PressedSlot(static_cast<int32_t>(self->user));
      if (slot != nullptr) {
        *slot = self;
      }
    }
    XuiClass_Button_c___MePlayPressEffect(self);
  }
  return state->refused == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8228F358, XuiClass_Button_c___MeDoPress);

// XuiClass_Button_c::_MePlayPressEffect(this): the select sound (at 0.7) when the button's id starts with buttonA, B,
// X, Y or Back and its scene is shown. The id is read into the shared text buffer's place, which is cleared first; the
// original compares guest address 0 when the button has no id, natively an empty id.
void XuiClass_Button_c___MePlayPressEffect(uiXuiButton_s* self) {
  char16_t* buffer = uiTextBuffer();
  const char16_t* id = buffer;
  buffer[0] = 0;
  XuiClass_Button_c___MeGetParentScene(&self->impl.handle, &id);
  if (id == nullptr) {
    id = u"";
  }
  const bool known = libcmt::wcsncmp(id, u"buttonA", 7) == 0 || libcmt::wcsncmp(id, u"buttonB", 7) == 0 || libcmt::wcsncmp(id, u"buttonX", 7) == 0 || libcmt::wcsncmp(id, u"buttonY", 7) == 0 || libcmt::wcsncmp(id, u"buttonBack", 10) == 0;
  if (!known) {
    return;
  }
  const uiXuiScene_s* parent = ParentScene(self);
  if (uiXuiElementIsShown(parent->handle) == 0) {
    return;
  }
  char cue[kCueIdSize];
  std::memcpy(cue, kCueSelectItem, sizeof(kCueSelectItem));
  std::memset(cue + sizeof(kCueSelectItem), 0, kCueIdSize - sizeof(kCueSelectItem));
  app::appScene_s* soundScene = uiXuiSystemGetSceneWorkspace(parent->system, 0);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(soundScene, &token, nullptr, nullptr, kPressVolume);
}
DETIP_NATIVE(sub_8228F500, XuiClass_Button_c___MePlayPressEffect);

// XuiClass_Button_c::_MeOnGhouliesKeyDown(this, msg, handled): a key press for the button: not while its scene is busy
// with the scenes active, not while another button holds the user's press, only when enabled, focused (or with
// UnfocusedInput), on the press key (or any with AcceptAllInput) and from the button's user. The scene must take the
// key (+0x0C) and no app scene slot may be in state 20; an idle key state is then pressed, the message keeping a press
// the scene took. S_OK.
int32_t XuiClass_Button_c___MeOnGhouliesKeyDown(uiXuiButton_s* self, uiXuiGameMessage_s* msg, uint32_t* handled) {
  const uiXuiScene_s* busyScene = ParentScene(self);
  if (msg->active != 0 && busyScene->desc.busy != 0) {
    return kXuiOk;
  }
  if (PressedButton(static_cast<int32_t>(self->user)) != nullptr && self->keepPress == 0) {
    return kXuiOk;
  }
  if (uiXuiControlIsEnabled(self->impl.handle) == 0) {
    return kXuiOk;
  }
  const uiXuiGameKey_s* key = static_cast<const uiXuiGameKey_s*>(msg->base.data.get());
  if (self->unfocusedInput == 0 && key->focus != self->impl.handle) {
    return kXuiOk;
  }
  if (self->acceptAllInput == 0 && key->key != self->pressKey) {
    return kXuiOk;
  }
  const uint32_t code = key->key;
  const uint32_t user = key->user;
  uiXuiScene_s* scene = ParentScene(self);
  if (self->userKnown == 0) {
    const uint32_t sceneUser = scene->user;
    self->userKnown = 1;
    self->user = sceneUser;
  }
  const uint32_t buttonUser = self->user;
  if (buttonUser != kAnyUser && user != buttonUser) {
    return kXuiOk;
  }
  if (scene->vtable->canHandleButton(scene, self->impl.handle, code, user) == 0) {
    return kXuiOk;
  }
  for (uint32_t index = 0; index < kSceneSlotCount; ++index) {
    if (app::appSceneSlotGetId(app::appSceneGetSlot(index)) == kSceneSlotStateBusy) {
      return kXuiOk;
    }
  }
  const uint32_t pressKey = key->key;
  if (State(self, StateIndexOfKey(pressKey))->mode != kXuiButtonIdle) {
    return kXuiOk;
  }
  const uint32_t pressed = XuiClass_Button_c___MeDoPress(self, pressKey, key->user, msg->result);
  if (pressed != 0) {
    msg->result = pressed;
  }
  *handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_8228F670, XuiClass_Button_c___MeOnGhouliesKeyDown);

// XuiClass_Button_c::_MeOnGhouliesKeyUp(this, msg, handled): a key release for the button (the key down's filters
// without the enable and focus tests): a state of the key that is not idle tells the scene the key went up and is
// released, and the message says whether the scene took the press. S_OK.
int32_t XuiClass_Button_c___MeOnGhouliesKeyUp(uiXuiButton_s* self, uiXuiGameMessage_s* msg, uint32_t* handled) {
  uiXuiScene_s* scene = ParentScene(self);
  if (msg->active != 0 && scene->desc.busy != 0) {
    return kXuiOk;
  }
  const uiXuiGameKey_s* key = static_cast<const uiXuiGameKey_s*>(msg->base.data.get());
  if (self->acceptAllInput == 0 && key->key != self->pressKey) {
    return kXuiOk;
  }
  const uint32_t buttonUser = self->user;
  if (buttonUser != kAnyUser && key->user != buttonUser) {
    return kXuiOk;
  }
  const uint32_t code = key->key;
  uiXuiButtonState_s* state = State(self, StateIndexOfKey(code));
  if (state->mode == kXuiButtonIdle) {
    return kXuiOk;
  }
  XuiClass_Scene___MeOnNotifyKeyUp(scene, self->impl.handle, code, self->pressUser);
  const uint32_t refused = state->refused;
  state->released = 1;
  msg->result = refused == 0 ? 1u : 0u;
  *handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_8228F850, XuiClass_Button_c___MeOnGhouliesKeyUp);

// XuiClass_Button_c::_MeDoHeldReleaseStuff(this, state, index, force): a released state (or any, with force) goes
// idle, plays the release animation unless the button has a hold, and when the scene took the press tells it the hold
// ended (+0x0C asks, +0x44 ends the hold) and lets the button's user entry go.
void XuiClass_Button_c___MeDoHeldReleaseStuff(uiXuiButton_s* self, uiXuiButtonState_s* state, uint32_t index, uint32_t force) {
  if (state->released == 0 && force == 0) {
    return;
  }
  state->released = 0;
  state->mode = kXuiButtonIdle;
  if (self->hasHold == 0) {
    XuiClass_Button_c___MePlayKeyframedAnim(self, 6, 7, 0);
  }
  if (state->refused != 0) {
    return;
  }
  uiXuiScene_s* scene = ParentScene(self);
  const uint32_t code = KeyOfState(index);
  const uint32_t pressUser = self->pressUser;
  const uiXuiHandle handle = self->impl.handle;
  if (scene->vtable->canHandleButton(scene, handle, code, pressUser) != 0) {
    HoldEndSlot(scene->vtable)(scene, handle, code, pressUser);
  }
  const int32_t user = static_cast<int32_t>(self->user);
  ReleasePressedButton(self, user, PressedButton(user));
}
DETIP_NATIVE(sub_8228FE48, XuiClass_Button_c___MeDoHeldReleaseStuff);

// XuiClass_Button_c::Flash(this, show): the help_flash child of the button's visual (found once) shown or hidden.
void XuiClass_Button_c__Flash(uiXuiButton_s* self, uint32_t show) {
  if (uiXuiHandleIsValid(self->flash) == 0) {
    uiXuiHandle visual = 0;
    if (uiXuiControlGetVisual(self->impl.handle, &visual) >= 0) {
      uiXuiElementGetChildById(visual, u"help_flash", &self->flash);
    }
  }
  const uiXuiHandle flash = self->flash;
  if (uiXuiHandleIsValid(flash) != 0) {
    XuiElementSetShow(flash, show);
  }
}
DETIP_NATIVE(sub_8228FFB0, XuiClass_Button_c__Flash);

// XuiClass_Button_c::_MeMapKeyCodeToStateIndex(code): the state of a key code (less VK_PAD_A, 0 to 55): the 8 face
// keys, then the dpad, left thumb and right thumb directions in groups of 8; -1 for the codes between the groups. The
// original's jump table traps out of range; every caller checks.
int32_t XuiClass_Button_c___MeMapKeyCodeToStateIndex(uint32_t code) {
  if (code >= kKeyCodeCount) {
    std::abort();
  }
  if ((code & 8) != 0) {
    return -1;
  }
  return static_cast<int32_t>(((code >> 4) << 3) + (code & 7));
}
DETIP_NATIVE(sub_82290040, XuiClass_Button_c___MeMapKeyCodeToStateIndex);

// XuiClass_Button_c::_MeMapStateIndexToKeyCode(index): the key code of a state (0 to 31). The original's jump table
// traps out of range; every caller checks.
uint32_t XuiClass_Button_c___MeMapStateIndexToKeyCode(uint32_t index) {
  if (index >= kXuiButtonStateCount) {
    std::abort();
  }
  return kXuiButtonKeyA + ((index >> 3) << 4) + (index & 7);
}
DETIP_NATIVE(sub_82290240, XuiClass_Button_c___MeMapStateIndexToKeyCode);

// XuiClass_Button_c::_MeFindKeyframes(this): the ten named frames of the button's visual found once. Whether they all
// were. A frame missing leaves the search to be tried again; the original does so every tick, this once the button has
// another visual.
uint32_t XuiClass_Button_c___MeFindKeyframes(uiXuiButton_s* self) {
  if (self->keyframesFound != 0) {
    return self->keyframesFound;
  }
  uiXuiHandle visual = 0;
  if (uiXuiControlGetVisual(self->impl.handle, &visual) < 0 || visual == self->visualWithoutKeyframes) {
    return self->keyframesFound;
  }
  self->keyframesFound = 1;
  for (uint32_t index = 0; index < kXuiButtonKeyframeCount; ++index) {
    if (uiXuiElementFindNamedFrame(visual, kKeyframeNames[index], &self->keyframes[index]) < 0) {
      self->keyframesFound = 0;
      self->visualWithoutKeyframes = visual;
      break;
    }
  }
  return self->keyframesFound;
}
DETIP_NATIVE(sub_822903E0, XuiClass_Button_c___MeFindKeyframes);

// XuiClass_Button_c::_MePlayKeyframedAnim(this, from, to, loop): the visual's timeline played from keyframe `from` to
// `to` when the keyframes were found and the button plays animations and has keyframes. 1 when it played, else 0.
uint32_t XuiClass_Button_c___MePlayKeyframedAnim(uiXuiButton_s* self, uint32_t from, uint32_t to, uint32_t loop) {
  if (self->keyframesFound == 0 || self->playsAnims == 0 || self->hasKeyframes == 0) {
    return 0;
  }
  uiXuiHandle visual = 0;
  int32_t result = uiXuiControlGetVisual(self->impl.handle, &visual);
  if (result >= 0) {
    const int32_t start = self->keyframes[from];
    const int32_t end = self->keyframes[to];
    result = ElementPlayTimeline(&visual, start, start, end, loop, 0);
  }
  return result >= 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82290478, XuiClass_Button_c___MePlayKeyframedAnim);

// The button's press effect tick (name proposed: XuiClass_Button_c::_MeTickPressEffect)(this): while the effect time
// is finite it counts down; the effect element gets its scale and opacity from the pinata ui system's press effect curves
// at the elapsed share of the effect's length, and goes transparent once the time is up (or the element is gone), the
// time back to NaN.
void XuiClass_Button_c___MeTickPressEffect(uiXuiButton_s* self) {
  const float time = self->effectTime;
  if ((std::bit_cast<uint32_t>(time) & kExponentMask) == kExponentMask) {
    return;
  }
  if (uiXuiHandleIsValid(self->effect) != 0) {
    const float left = time - app::appGetDeltaTick();
    self->effectTime = left;
    const float length = uiSystemPinataGetPressEffectLength();
    const float remaining = length - left;
    const float elapsed = std::max(0.0f, remaining);
    const float t = elapsed / length;
    const float scale = ml::mlSplineCatmullRom(kEffectKeys, t, uiSystemPinataGetPressEffectScaleKeys(), 0);
    const ml::mlVec scaleVector = {scale, scale, 1.0f};
    const float opacity = ml::mlSplineCatmullRom(kEffectKeys, t, uiSystemPinataGetPressEffectOpacityKeys(), 0);
    ElementSetOpacity(&self->effect, opacity);
    CXuiElement__SetScale(&self->effect, &scaleVector);
    if (self->effectTime > 0.0f) {
      return;
    }
    ElementSetOpacity(&self->effect, 0.0f);
  }
  self->effectTime = kNaN;
}
DETIP_NATIVE(sub_82290528, XuiClass_Button_c___MeTickPressEffect);

// XuiClass_Button_c::Press(this, user): a press of the press key by `user` when no other button holds the user's press
// (or this one keeps it) and the button is enabled.
void XuiClass_Button_c__Press(uiXuiButton_s* self, uint32_t user) {
  if (PressedButton(static_cast<int32_t>(self->user)) != nullptr && self->keepPress == 0) {
    return;
  }
  if (uiXuiControlIsEnabled(self->impl.handle) == 0) {
    return;
  }
  XuiClass_Button_c___MeDoPress(self, self->pressKey, user, 0);
}
DETIP_NATIVE(sub_82290628, XuiClass_Button_c__Press);

// XuiClass_Button_c::_MeGetParentScene(handle, id) (CXuiElement::GetId by what it does): the id of the element of the
// handle at `handle` into id (cleared first). S_OK, or kXuiNoElement when the handle is not an element.
int32_t XuiClass_Button_c___MeGetParentScene(const uiXuiHandle* handle, const char16_t** id) {
  const uiXuiHandle object = *handle;
  *id = nullptr;
  const uiXuiHandle element = ElementOfHandle(object);
  if (element == 0) {
    return kXuiNoElement;
  }
  *id = uiXuiElementGetId(element);
  return kXuiOk;
}
DETIP_NATIVE(sub_82290898, XuiClass_Button_c___MeGetParentScene);

namespace {

// The scene told that the key of state `index` ended a press or started a hold: while the button is enabled the scene
// is asked (+0x0C) and then told through the slot `slot` picks, and when it is not the key is cancelled.
void TellSceneKeyEnded(uiXuiButton_s* self, uint32_t index, SceneSlotFunc slot) {
  if (uiXuiControlIsEnabled(self->impl.handle) != 0) {
    uiXuiScene_s* scene = ParentScene(self);
    const uint32_t code = KeyOfState(index);
    const uint32_t pressUser = self->pressUser;
    const uiXuiHandle handle = self->impl.handle;
    if (scene->vtable->canHandleButton(scene, handle, code, pressUser) != 0) {
      slot(scene->vtable)(scene, handle, code, pressUser);
    }
    return;
  }
  uiXuiScene_s* scene = ParentScene(self);
  const uint32_t code = KeyOfState(index);
  XuiClass_Scene___MeOnNotifyKeyCancel(scene, self->impl.handle, code, self->pressUser);
}

// A held state whose key went up: idle again, the release animation played unless the button has a hold, and when the
// scene took the press it is told the hold ended (+0x44) and the button's user entry let go.
void TickHeldState(uiXuiButton_s* self, uiXuiButtonState_s* state, uint32_t index) {
  if (state->released == 0) {
    return;
  }
  state->mode = kXuiButtonIdle;
  state->released = 0;
  if (self->hasHold == 0) {
    XuiClass_Button_c___MePlayKeyframedAnim(self, 6, 7, 0);
  }
  if (state->refused != 0) {
    return;
  }
  uiXuiScene_s* scene = ParentScene(self);
  const uint32_t code = KeyOfState(index);
  const uint32_t pressUser = self->pressUser;
  const uiXuiHandle handle = self->impl.handle;
  if (scene->vtable->canHandleButton(scene, handle, code, pressUser) != 0) {
    HoldEndSlot(scene->vtable)(scene, handle, code, pressUser);
  }
  const int32_t user = static_cast<int32_t>(self->user);
  ReleasePressedButton(self, user, PressedButton(user));
}

// A pressed state timed: once it has lasted the hold time it becomes a hold (a holdable button whose key is still
// down: the hold animation, the scene told through +0x40) or ends (the scene told the key went up unless holdable, the
// release animation, the scene told through +0x48 and the user entry cleared unless the button keeps its press).
void TickPressedState(uiXuiButton_s* self, uiXuiButtonState_s* state, uint32_t index, uiXuiScene_s* scene) {
  const float time = state->time + app::appGetDeltaTick();
  state->time = time;
  if (self->holdTime > time) {
    return;
  }
  if (state->released == 0 && self->holdable != 0) {
    state->mode = kXuiButtonHeld;
    if (self->hasHold == 0) {
      XuiClass_Button_c___MePlayKeyframedAnim(self, 4, 5, 1);
    }
    if (state->refused != 0) {
      return;
    }
    TellSceneKeyEnded(self, index, HoldStartSlot);
    return;
  }
  state->mode = kXuiButtonIdle;
  state->released = 0;
  if (self->holdable == 0) {
    const uint32_t code = KeyOfState(index);
    XuiClass_Scene___MeOnNotifyKeyUp(scene, self->impl.handle, code, self->pressUser);
  }
  if (self->hasHold == 0) {
    XuiClass_Button_c___MePlayKeyframedAnim(self, 6, 7, 0);
  }
  if (state->refused != 0) {
    return;
  }
  TellSceneKeyEnded(self, index, PressSlot);
  if (self->keepPress != 0) {
    return;
  }
  uiXuiButton_s** slot = PressedSlot(static_cast<int32_t>(self->user));
  if (slot != nullptr) {
    *slot = nullptr;
  }
}

}  // namespace

// XuiClass_Button_c::_MeOnGhouliesTick(this, msg, handled): unless the scenes are active and the button's scene is
// busy, the press effect and keyframes ticked, then every key state (all 32 with AcceptAllInput, else the press key's)
// timed: pressed states become holds or end, released holds go idle, and any other state clears the hold flag. Marks
// the message handled; S_OK.
int32_t XuiClass_Button_c___MeOnGhouliesTick(uiXuiButton_s* self, uiXuiGameMessage_s* msg, uint32_t* handled) {
  uiXuiScene_s* scene = ParentScene(self);
  if (msg->active == 0 || scene->desc.busy == 0) {
    XuiClass_Button_c___MeTickPressEffect(self);
    XuiClass_Button_c___MeFindKeyframes(self);
    int32_t first = 0;
    int32_t end = static_cast<int32_t>(kXuiButtonStateCount);
    if (self->acceptAllInput == 0) {
      first = StateIndexOfKey(self->pressKey);
      end = first + 1;
    }
    for (int32_t index = first; index < end; ++index) {
      uiXuiButtonState_s* state = State(self, index);
      const int32_t mode = state->mode;
      if (mode == kXuiButtonPressed) {
        TickPressedState(self, state, static_cast<uint32_t>(index), scene);
      } else if (mode == kXuiButtonHeld) {
        TickHeldState(self, state, static_cast<uint32_t>(index));
      } else {
        self->hasHold = 0;
      }
    }
  }
  *handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_8228F940, XuiClass_Button_c___MeOnGhouliesTick);

const uiXuiElementFuncs_s* XuiClass_Button_cGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClass_Button_c__DispatchMessageMap;
    funcs->deletingDestructor = XuiClass_Button_c__vector_deleting_dtor;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui

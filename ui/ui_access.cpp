// ui, what the game reads of XUI's own objects and classes inline on the console, under the names its pending
// headers declare: an element object's fields (the object of a built in class is the runtime's Element), the classes XUI
// keeps in statics, the users' focus, and the few element calls ui_xui_pending.h does not have.

#include "game/ui/ui_xui/ui_xui_pending.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui {

using namespace runtime;

namespace {

Element* Object(void* object) {
  return static_cast<Element*>(object);
}

const Element* Object(const void* object) {
  return static_cast<const Element*>(object);
}

// The words of XUI's scene object the game sets by their offset: held while a scene is made (+72) and after (+76).
constexpr uint32_t kSceneWord48 = 72;
constexpr uint32_t kSceneWord4C = 76;

// The focus slots: the four users', then the any user one.
constexpr uint32_t kAnyUserSlot = 4;

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The classes
// ---------------------------------------------------------------------------------------------------------------------

// XuiImage's (0x83E9D28C), XuiText's (0x83E9D284) and XuiScene's (0x83E9D2A0).
uiXuiClass_s* uiXuiImageClass() {
  return BuiltIn(BuiltInKind::kImage);
}

// XuiFigure's (0x83E9D294).
uiXuiClass_s* uiXuiFigureClass() {
  return BuiltIn(BuiltInKind::kFigure);
}

const uiXuiClass_s* uiXuiGetElementClass() {
  return BuiltIn(BuiltInKind::kImage);
}

const uiXuiClass_s* uiXuiGetTextClass() {
  return BuiltIn(BuiltInKind::kText);
}

uiXuiClass_s* uiXuiPauseSceneClass() {
  return BuiltIn(BuiltInKind::kScene);
}

// ---------------------------------------------------------------------------------------------------------------------
// A scene object's words and its transitions
// ---------------------------------------------------------------------------------------------------------------------

void uiXuiPauseSceneSetWord(void* object, uint32_t offset, uint32_t value) {
  SceneState* const scene = Object(object)->scene.get();
  if (scene == nullptr) {
    return;
  }
  if (offset == kSceneWord48) {
    scene->fromIndex = value;
  } else if (offset == kSceneWord4C) {
    scene->toIndex = value;
  }
}

// The transition a scene keeps (+40): none, as the runtime keeps no transition visuals.
uint32_t uiXuiPauseSceneGetTransition([[maybe_unused]] const void* object) {
  return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Elements
// ---------------------------------------------------------------------------------------------------------------------

// XuiElementEnableInput(element, enable) (826B3C60).
int32_t uiXuiElementEnableInput(uiXuiHandle element, uint32_t enable) {
  Element* const at = ElementOf(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  at->inputDisabled = enable == 0;
  return kXuiOk;
}

void uiXuiElementGetPivot(uiXuiHandle element, ml::mlVec* pivot) {
  if (const Element* const at = ElementOf(element)) {
    *pivot = at->pivot;
  }
}

// XuiElementSetPivot(element, pivot): the point the element scales and turns about. kXuiNoElement for a stale handle.
int32_t uiXuiElementSetPivot(uiXuiHandle element, const ml::mlVec* pivot) {
  Element* const at = ElementOf(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  at->pivot = *pivot;
  return kXuiOk;
}

void uiXuiElementUnlink(uiXuiHandle element) {
  if (Element* const at = ElementOf(element)) {
    Unlink(at);
  }
}

// XuiElementHasFocus(element) (826B2B88): whether any user's focus is on the element itself.
int32_t uiXuiElementHasFocus(uiXuiHandle element) {
  const Element* const at = ElementOf(element);
  for (uint32_t user = 0; at != nullptr && user <= kAnyUserSlot; ++user) {
    if (UserFocus(user) == at) {
      return 1;
    }
  }
  return 0;
}

// The element a user's focus is on, and the any user focus, 0 for none.
uiXuiHandle uiXuiGetUserFocus(uint32_t user) {
  return uiXuiGetFocus(user);
}

uiXuiHandle uiXuiGetNoUserFocus() {
  return uiXuiGetFocus(kXuiAnyUser);
}

// An element object's opacity scale (+20), its parent (+40) and a text object's text (+32).
float uiXuiElementObjectGetOpacity(const void* element) {
  return Object(element)->drawScale;
}

void uiXuiElementSetOpacity(void* object, float opacity) {
  Object(object)->drawScale = opacity;
}

uiXuiHandle uiXuiElementObjectGetParentHandle(const void* element) {
  const Element* const parent = Object(element)->parent;
  return parent != nullptr ? parent->Outer() : 0;
}

const char16_t* uiXuiTextGetText(const void* text) {
  return Object(text)->text.c_str();
}

void uiXuiElementPlayTimeline(void* element, uint32_t start, uint32_t initial, uint32_t end, uint32_t loop, uint32_t recurse) {
  uiXuiElementPlayTimeline(Object(element)->Outer(), static_cast<int32_t>(start), static_cast<int32_t>(initial), static_cast<int32_t>(end), loop, recurse);
}

}  // namespace detip::native::ui

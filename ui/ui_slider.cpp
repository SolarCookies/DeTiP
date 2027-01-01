// ui, sliders: XUI's XuiSlider (Xui::XuiSliderElement), its range and value and how its visual shows them. A
// slider's visual has a SliderBody group whose timeline runs from the state's start frame (Normal, Focus and their
// Disable forms) to its end (EndNormal and so on); the slider holds that timeline still at the frame its value falls on,
// so the frames between are the steps of a meter. Its SliderThumb, when the body has one, plays its own state's range.
//
// The game's meters (the avatar meter's water and happiness, the race HUD's and the lobby's speedometers, the audio
// options' sliders) set the range and the value (CXuiSlider::SetRange and SetValue). Not done: the scroll ends
// (ScrollMin and ScrollMax, which no skin of the game has), the key and timer input of a focused slider, and the value
// changing and changed notifications, which no class of the game answers.

#include <algorithm>
#include <cstdint>
#include <string_view>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui {

namespace runtime {

namespace {

// The visual states a slider part shows (Xui::GetPartStateTimes, 826CDAE8).
constexpr char16_t kNormal[] = u"Normal";
constexpr char16_t kEndNormal[] = u"EndNormal";
constexpr char16_t kFocus[] = u"Focus";
constexpr char16_t kEndFocus[] = u"EndFocus";
constexpr char16_t kNormalDisable[] = u"NormalDisable";
constexpr char16_t kEndNormalDisable[] = u"EndNormalDisable";
constexpr char16_t kFocusDisable[] = u"FocusDisable";
constexpr char16_t kEndFocusDisable[] = u"EndFocusDisable";

// The frames a named frame of the part's timeline marks, -1 for a name it lacks.
int32_t NamedFrame(Element* part, const char16_t* name) {
  int32_t frame = -1;
  uiXuiElementFindNamedFrame(part->Outer(), name, &frame);
  return frame;
}

// Xui::GetPartStateTimes(part, enabled, focused, start, end) (826CDAE8): the start and end frames of the part's range
// for the slider's state: Focus while focused, Normal while not, each Disable form while the slider is disabled and the
// part has it; Normal when the part lacks the state's frames. Both -1 when it has no Normal range either.
void PartStateTimes(Element* part, bool enabled, bool focused, int32_t* start, int32_t* end) {
  const char16_t* first = focused ? kFocus : kNormal;
  const char16_t* last = focused ? kEndFocus : kEndNormal;
  if (!enabled) {
    const char16_t* disabled = focused ? kFocusDisable : kNormalDisable;
    if (NamedFrame(part, disabled) >= 0) {
      first = disabled;
      last = focused ? kEndFocusDisable : kEndNormalDisable;
    }
  }
  *start = NamedFrame(part, first);
  *end = NamedFrame(part, last);
  if (*start < 0 || *end < 0) {
    *start = NamedFrame(part, kNormal);
    *end = NamedFrame(part, kEndNormal);
  }
}

// The direct child of an element with that id, null for none.
Element* ChildById(Element* element, std::u16string_view id) {
  if (element == nullptr) {
    return nullptr;
  }
  for (Element* child : element->children) {
    if (child->id == id) {
      return child;
    }
  }
  return nullptr;
}

// The slider's SliderBody: the child of that id of its visual (XUI finds it as the visual is attached).
Element* SliderBody(Element* slider) {
  if (slider->children.empty() || !ElementIsA(slider->children.front(), BuiltIn(BuiltInKind::kVisual))) {
    return nullptr;
  }
  return ChildById(slider->children.front(), u"SliderBody");
}

// Xui::XuiSliderElement::SetValue (826CD530): the value kept within the range.
void SetSliderValue(Element* slider, int32_t value) {
  SliderState& state = slider->slider;
  value = std::max(value, state.rangeMin);
  value = std::min(value, state.rangeMax);
  state.value = value;
}

}  // namespace

// Xui::XuiSliderElement::UpdateProgressState (826CDC10): the body's timeline held at the frame of the value, as far
// through the state's range as the value is through the slider's range (its end for a range of no width); with
// `withThumb` the thumb plays its state's range, looping.
void SliderShowProgress(Element* slider, bool focused, bool withThumb) {
  Element* body = SliderBody(slider);
  if (body == nullptr) {
    return;
  }
  const bool enabled = slider->enabled;
  if (uiXuiTimeline_s* timeline = TimelineOf(body)) {
    int32_t start = -1;
    int32_t end = -1;
    PartStateTimes(body, enabled, focused, &start, &end);
    if (start >= 0 && end >= 0) {
      const SliderState& state = slider->slider;
      int32_t frame = end;
      if (state.rangeMax != state.rangeMin) {
        frame = (state.value - state.rangeMin) * (end - start) / (state.rangeMax - state.rangeMin) + start;
      }
      Play(timeline, frame, frame, frame, true);
    }
  }
  if (!withThumb) {
    return;
  }
  Element* thumb = ChildById(body, u"SliderThumb");
  if (thumb == nullptr) {
    return;
  }
  int32_t start = -1;
  int32_t end = -1;
  PartStateTimes(thumb, enabled, focused, &start, &end);
  if (start >= 0 && end >= 0) {
    uiXuiElementPlayTimeline(thumb->Outer(), start, start, end, 1, 1);
  }
}

// A slider's property from its scene data (XuiSliderElement's property setters, 826A5428 to 826A5530): its range ends,
// its value (kept within the range) and its step. False for a property it has not.
bool SliderSetProp(Element* slider, std::u16string_view name, int32_t value) {
  SliderState& state = slider->slider;
  if (name == u"RangeMin") {
    state.rangeMin = value;
  } else if (name == u"RangeMax") {
    state.rangeMax = value;
  } else if (name == u"Value") {
    SetSliderValue(slider, value);
  } else if (name == u"Step") {
    state.step = value;
  } else {
    return false;
  }
  return true;
}

}  // namespace runtime

using namespace runtime;

namespace {

Element* Slider(void* object) {
  return static_cast<Element*>(object);
}

}  // namespace

// XuiSlider's class (0x83D2675C): its element objects are the runtime's elements.
uiXuiClass_s* uiXuiSliderClass() {
  return BuiltIn(BuiltInKind::kSlider);
}

// Xui::XuiSliderElement::SetValue(slider, value) (826CD530): the value within the range, then shown on the visual.
void uiXuiSliderElementSetValue(void* slider, int32_t value) {
  Element* element = Slider(slider);
  SetSliderValue(element, value);
  SliderShowProgress(element, uiXuiElementTreeHasFocus(element->Outer()) != 0, false);
}

// The slider's range (its +16 and +20), which CXuiSlider::SetRange writes before it sets the value again.
void uiXuiSliderElementSetRangeFields(void* slider, int32_t min, int32_t max) {
  SliderState& state = Slider(slider)->slider;
  state.rangeMin = min;
  state.rangeMax = max;
}

// The slider's value (its +24).
int32_t uiXuiSliderElementGetValue(const void* slider) {
  return static_cast<const Element*>(slider)->slider.value;
}

// The slider's step (its +28), which CXuiSlider::SetStep writes.
void uiXuiSliderElementSetStepField(void* slider, int32_t step) {
  Slider(slider)->slider.step = step;
}

// The slider's acceleration delay and acceleration (its +32 and +36), which CXuiSlider::SetAccel writes.
void uiXuiSliderElementSetAccelFields(void* slider, int32_t accelDelay, int32_t accel) {
  SliderState& state = Slider(slider)->slider;
  state.accelDelay = accelDelay;
  state.accel = accel;
}

// CXuiSlider::GetValue(handle), inlined by the competition show (sub_823B9698): the handle cast to the slider class
// (XuiDynamicCast), its object (XuiObjectFromHandle) and its value (+24); kXuiSliderNoValue when it is no slider.
uint32_t uiXuiSliderValueOf(uiXuiHandle handle) {
  const uiXuiHandle slider = uiXuiDynamicCast(handle, uiXuiSliderClass());
  if (slider == 0) {
    return kXuiSliderNoValue;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(slider, &object) < 0 || object == nullptr) {
    return kXuiSliderNoValue;
  }
  return static_cast<uint32_t>(uiXuiSliderElementGetValue(object));
}

}  // namespace detip::native::ui

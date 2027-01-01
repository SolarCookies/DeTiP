// ui, tab scenes: XUI's XuiTabScene (Xui::XuiTabSceneElement), a scene whose pages are its children Tab1, Tab2
// and on, one shown at a time. Its properties (Xui::XuiTabSceneElement::_GetPropDef, 826A6358) are TabCount and
// DefaultTab (both 1 unless set) and the flags Wrap, UserInterrupt, VerticalTabs and NoAutoHide. The game's avatar info
// card turns its pages through it (AvatarInfoDisplay::GotoTab) and sets a flag of its own on it first.
//
// Not done: the pad's paging (the shoulder and stick keys of XuiTabSceneElement::ObjectProc, 826D17B0), which the card
// switches off with its flag, and the focus handed to the shown tab on XM_SET_FOCUS.

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_pending.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui {

namespace runtime {

// The tab scene's state (Xui::XuiTabSceneElement +4 to +20).
struct TabSceneState {
  uint32_t flags = 0;                // +4 kTabScene*
  uint32_t count = 1;                // +8 TabCount
  uint32_t current = UINT32_MAX;     // +12 the tab shown, none until the first is
  uiXuiHandle currentTab = 0;        // +16 its element
  uint32_t defaultTab = 1;           // +20 DefaultTab, counted from 1
};

namespace {

// The flags (+4): the properties' bits, the game's own and whether a tab's transition runs.
constexpr uint32_t kTabSceneWrap = 1;
constexpr uint32_t kTabSceneUserInterrupt = 2;
constexpr uint32_t kTabSceneTransitioning = 8;
constexpr uint32_t kTabSceneVertical = 16;
constexpr uint32_t kTabSceneNoAutoHide = 32;

// The messages around a tab change: the query whether the tabs stay as the scene file left them (answered by no class
// of the game, so they are hidden), and what the tab left and the tab shown are told.
constexpr uint32_t kXmTabQueryKeepShown = 3000;
constexpr uint32_t kXmTabShown = 2032;
constexpr uint32_t kXmTabHidden = 2033;

constexpr int32_t kXuiOk = 0;
constexpr int32_t kXuiInvalidArg = static_cast<int32_t>(0x80070057u);
constexpr int32_t kNoFrame = -1;

// A number's digits as XUI's swprintf("%u") writes them.
std::u16string Digits(uint32_t value) {
  const std::string digits = std::to_string(value);
  return std::u16string(digits.begin(), digits.end());
}

uint32_t PropWord(const Element* element, std::u16string_view name, uint32_t fallback) {
  const NamedValue* prop = FindValue(element, name);
  return prop != nullptr ? prop->value.value : fallback;
}

// The state, made from the scene's properties the first time it is asked for.
TabSceneState& StateOf(Element* scene) {
  if (scene->tabScene == nullptr) {
    auto state = std::make_shared<TabSceneState>();
    state->count = PropWord(scene, u"TabCount", 1);
    state->defaultTab = PropWord(scene, u"DefaultTab", 1);
    const std::pair<std::u16string_view, uint32_t> flags[] = {{u"Wrap", kTabSceneWrap}, {u"UserInterrupt", kTabSceneUserInterrupt}, {u"VerticalTabs", kTabSceneVertical}, {u"NoAutoHide", kTabSceneNoAutoHide}};
    for (const auto& [name, bit] : flags) {
      if (PropWord(scene, name, 0) != 0) {
        state->flags |= bit;
      }
    }
    scene->tabScene = std::move(state);
  }
  return *scene->tabScene;
}

// Tab<index + 1>, the child that is the tab of that index, 0 for none.
uiXuiHandle TabOf(Element* scene, uint32_t index) {
  const std::u16string id = u"Tab" + Digits(index + 1);
  uiXuiHandle tab = 0;
  uiXuiElementGetChildById(scene->Outer(), id.c_str(), &tab);
  return tab;
}

void SendId(uiXuiHandle handle, uint32_t id) {
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, id);
  Send(ElementOf(handle), &msg);
}

// Xui::XuiTabSceneElement::HideTabs (826D1700): every tab but the current one hidden, unless NoAutoHide.
void HideTabs(Element* scene, const TabSceneState& state) {
  if ((state.flags & kTabSceneNoAutoHide) != 0) {
    return;
  }
  for (uint32_t index = 0; index < state.count; ++index) {
    const uiXuiHandle tab = TabOf(scene, index);
    if (tab != 0 && index != state.current) {
      uiXuiElementSetShow(tab, 0);
    }
  }
}

// Xui::XuiTabSceneElement::TabTransition (826D1258): the scene's timeline set to the transition's frame (when it has
// one; the original plays the one frame looped, natively once), the tab left hidden (unless NoAutoHide) and told, and
// the current tab found, shown and told.
void TabTransition(Element* scene, TabSceneState& state, int32_t frame) {
  if (frame != kNoFrame) {
    state.flags |= kTabSceneTransitioning;
    uiXuiTimeline_s* timeline = TimelineOf(scene);
    if (timeline != nullptr) {
      Play(timeline, frame, frame, frame, false);
    }
  }
  if (state.currentTab != 0) {
    if ((state.flags & kTabSceneNoAutoHide) == 0) {
      uiXuiElementSetShow(state.currentTab, 0);
    }
    SendId(state.currentTab, kXmTabHidden);
  }
  state.currentTab = TabOf(scene, state.current);
  if (state.currentTab != 0) {
    uiXuiElementSetShow(state.currentTab, 1);
    SendId(state.currentTab, kXmTabShown);
  }
}

// Xui::XuiTabSceneElement::GotoTab (826D15F8): the tab of that index shown, through the transition the scene's
// timeline names "<from>To<to>End" (the original's names: the index and the one after it, "2To1End" for the first).
// E_INVALIDARG for an index past the tabs; nothing for the tab already shown.
int32_t GotoTab(Element* scene, uint32_t index) {
  TabSceneState& state = StateOf(scene);
  if (index >= state.count) {
    return kXuiInvalidArg;
  }
  if (index == state.current) {
    return kXuiOk;
  }
  int32_t frame = kNoFrame;
  if (state.count > 1) {
    const std::u16string name = index != 0 ? Digits(index) + u"To" + Digits(index + 1) + u"End" : std::u16string(u"2To1End");
    uiXuiElementFindNamedFrame(scene->Outer(), name.c_str(), &frame);
  }
  state.current = index;
  const uiXuiHandle left = state.currentTab;
  TabTransition(scene, state, frame);
  if (left != 0 && (state.flags & kTabSceneNoAutoHide) == 0) {
    uiXuiElementSetShow(left, 0);
  }
  return kXuiOk;
}

}  // namespace

// XuiTabSceneElement::ObjectProc's messages (826D17B0): its init hides the tabs (unless a class answers the query) and
// shows the default tab when none is shown; its own timeline's end ends the transition.
bool TabSceneMessage(Element* scene, uiXuiMessage_s* msg) {
  if (msg->id == kXmInit) {
    TabSceneState& state = StateOf(scene);
    uiXuiMessage_s query{};
    uiXuiMessageInit(&query, kXmTabQueryKeepShown);
    Send(scene, &query);
    if (query.handled == 0) {
      HideTabs(scene, state);
    }
    if (state.current >= state.count) {
      const uint32_t defaultTab = state.defaultTab;
      GotoTab(scene, defaultTab == 0 || defaultTab > state.count ? 0 : defaultTab - 1);
    }
    return false;
  }
  if (msg->id == kXmNamedFrameStart) {  // the original clears it only for its own timeline's end
    StateOf(scene).flags &= ~kTabSceneTransitioning;
  }
  return false;
}

}  // namespace runtime

// The tab scene element's flags (+4), which the avatar info card reads and writes, and its GotoTab. The object is the
// tab scene's element (XuiObjectFromHandle of a built in class).
uint32_t uiXuiTabSceneElementGetFlags(const void* tabScene) {
  return runtime::StateOf(static_cast<runtime::Element*>(const_cast<void*>(tabScene))).flags;
}

void uiXuiTabSceneElementSetFlags(void* tabScene, uint32_t flags) {
  runtime::StateOf(static_cast<runtime::Element*>(tabScene)).flags = flags;
}

void uiXuiTabSceneElementGotoTab(void* tabScene, uint32_t page, [[maybe_unused]] uint32_t a) {
  runtime::GotoTab(static_cast<runtime::Element*>(tabScene), page);
}

}  // namespace detip::native::ui

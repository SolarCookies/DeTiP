// ui, objects: the handle table, the classes (XUI's built in ones and the game's registered ones), objects made
// and destroyed through their class, messages sent through a class chain, timers and properties.

#include <algorithm>
#include <cstring>
#include <deque>
#include <iterator>
#include <unordered_map>

#include "platform/platform_log.h"
#include "platform/platform_time.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui {

namespace runtime {

namespace {

// A slot of the handle table: the element and which of its levels the handle names. The serial goes up each time the
// slot is used again, so an old handle to it stops being valid.
struct Slot {
  uint16_t serial = 0;
  bool live = false;
  Element* element = nullptr;
  uint32_t level = 0;
};

// XUI's built in classes and their bases (xui_classes.json, exported from the IDB's class registrations). The game's
// classes derive from these by name.
struct BuiltInClass {
  BuiltInKind kind;
  const char16_t* name;
  const char16_t* base;
};
constexpr BuiltInClass kBuiltInClasses[] = {
    {BuiltInKind::kElement, u"XuiElement", nullptr},
    {BuiltInKind::kCanvas, u"XuiCanvas", u"XuiElement"},
    {BuiltInKind::kText, u"XuiText", u"XuiElement"},
    {BuiltInKind::kFigure, u"XuiFigure", u"XuiElement"},
    {BuiltInKind::kControl, u"XuiControl", u"XuiElement"},
    {BuiltInKind::kVisual, u"XuiVisual", u"XuiElement"},
    {BuiltInKind::kLabel, u"XuiLabel", u"XuiControl"},
    {BuiltInKind::kScene, u"XuiScene", u"XuiControl"},
    {BuiltInKind::kButton, u"XuiButton", u"XuiControl"},
    {BuiltInKind::kNavButton, u"XuiNavButton", u"XuiButton"},
    {BuiltInKind::kBackButton, u"XuiBackButton", u"XuiButton"},
    {BuiltInKind::kCheckbox, u"XuiCheckbox", u"XuiControl"},
    {BuiltInKind::kRadioButton, u"XuiRadioButton", u"XuiControl"},
    {BuiltInKind::kRadioGroup, u"XuiRadioGroup", u"XuiControl"},
    {BuiltInKind::kTextPresenter, u"XuiTextPresenter", u"XuiElement"},
    {BuiltInKind::kGroup, u"XuiGroup", u"XuiElement"},
    {BuiltInKind::kSound, u"XuiSound", u"XuiElement"},
    {BuiltInKind::kTransition, u"XuiTransition", u"XuiElement"},
    {BuiltInKind::kListItem, u"XuiListItem", u"XuiCheckbox"},
    {BuiltInKind::kScrollEnd, u"XuiScrollEnd", u"XuiControl"},
    {BuiltInKind::kScrollBar, u"XuiScrollBar", u"XuiControl"},
    {BuiltInKind::kList, u"XuiList", u"XuiControl"},
    {BuiltInKind::kCommonList, u"XuiCommonList", u"XuiList"},
    {BuiltInKind::kComboBox, u"XuiComboBox", u"XuiControl"},
    {BuiltInKind::kComboBoxList, u"XuiComboBoxList", u"XuiList"},
    {BuiltInKind::kProgressBar, u"XuiProgressBar", u"XuiControl"},
    {BuiltInKind::kSlider, u"XuiSlider", u"XuiControl"},
    {BuiltInKind::kEdit, u"XuiEdit", u"XuiControl"},
    {BuiltInKind::kCaret, u"XuiCaret", u"XuiControl"},
    {BuiltInKind::kMessageBox, u"XuiMessageBox", u"XuiScene"},
    {BuiltInKind::kImagePresenter, u"XuiImagePresenter", u"XuiElement"},
    {BuiltInKind::kImage, u"XuiImage", u"XuiElement"},
    {BuiltInKind::kTabScene, u"XuiTabScene", u"XuiScene"},
    {BuiltInKind::kNineGrid, u"XuiNineGrid", u"XuiElement"},
    {BuiltInKind::kEffect, u"XuiEffect", u"XuiElement"},
    {BuiltInKind::kTextureEffect, u"XuiTextureEffect", u"XuiEffect"},
    {BuiltInKind::kGrayscaleEffect, u"XuiGrayscaleEffect", u"XuiEffect"},
    {BuiltInKind::kRecolorEffect, u"XuiRecolorEffect", u"XuiEffect"},
    {BuiltInKind::kBrightPassEffect, u"XuiBrightPassEffect", u"XuiEffect"},
    {BuiltInKind::kEdgeEffect, u"XuiEdgeEffect", u"XuiEffect"},
    {BuiltInKind::kHVBlurEffect, u"XuiHVBlurEffect", u"XuiEffect"},
    {BuiltInKind::kHBlurEffect, u"XuiHBlurEffect", u"XuiEffect"},
    {BuiltInKind::kVBlurEffect, u"XuiVBlurEffect", u"XuiEffect"},
    {BuiltInKind::kHtmlPresenter, u"XuiHtmlPresenter", u"XuiElement"},
    {BuiltInKind::kHtmlElement, u"XuiHtmlElement", u"XuiElement"},
    {BuiltInKind::kHtmlControl, u"XuiHtmlControl", u"XuiControl"},
    {BuiltInKind::kVideo, u"XuiVideo", u"XuiElement"},
};

// The table is in the order of BuiltInKind, which BuiltIn finds a class by.
constexpr bool TableFollowsKinds() {
  for (size_t i = 0; i < std::size(kBuiltInClasses); ++i) {
    if (static_cast<size_t>(kBuiltInClasses[i].kind) != i) {
      return false;
    }
  }
  return std::size(kBuiltInClasses) == static_cast<size_t>(BuiltInKind::kCount);
}
static_assert(TableFollowsKinds());

struct State {
  std::vector<Slot> slots{Slot{}};  // slot 0 is never handed out
  std::vector<uint32_t> freeSlots;
  std::vector<std::unique_ptr<uiXuiClass_s>> classes;  // the built in ones first, by BuiltInKind; none is ever taken out
  std::unordered_map<std::u16string, uiXuiClass_s*> classByName;
  bool builtInsMade = false;

  // XuiSetTimer's timers (XUI's list at 0x83D2673C): the object, its id, the period and when it last fired.
  struct Timer {
    uiXuiHandle object = 0;
    uint32_t id = 0;
    uint32_t milliseconds = 0;
    uint64_t last = 0;
    bool removed = false;
  };
  std::vector<Timer> timers;
};

State& Runtime() {
  static State state;
  return state;
}

void MakeBuiltIns(State& state) {
  if (state.builtInsMade) {
    return;
  }
  state.builtInsMade = true;
  for (const BuiltInClass& entry : kBuiltInClasses) {
    auto xuiClass = std::make_unique<uiXuiClass_s>();
    xuiClass->name = entry.name;
    xuiClass->builtIn = true;
    if (entry.base != nullptr) {
      xuiClass->baseName = entry.base;
      xuiClass->base = state.classByName.at(entry.base);
      xuiClass->depth = xuiClass->base->depth + 1;
    }
    state.classByName[xuiClass->name] = xuiClass.get();
    state.classes.push_back(std::move(xuiClass));
  }
}

uiXuiClass_s* FindByName(std::u16string_view name) {
  State& state = Runtime();
  MakeBuiltIns(state);
  const auto found = state.classByName.find(std::u16string(name));
  return found != state.classByName.end() ? found->second : nullptr;
}

// The place of each child from `first` on noted in it again, after one was put in or taken out there.
void NumberSiblings(const std::vector<Element*>& siblings, size_t first) {
  for (size_t i = first; i < siblings.size(); ++i) {
    siblings[i]->siblingIndex = i;
  }
}

uiXuiHandle NewHandle(Element* element, uint32_t level) {
  State& state = Runtime();
  uint32_t index = 0;
  if (!state.freeSlots.empty()) {
    index = state.freeSlots.back();
    state.freeSlots.pop_back();
  } else {
    index = static_cast<uint32_t>(state.slots.size());
    state.slots.emplace_back();
  }
  Slot& slot = state.slots[index];
  slot.serial = static_cast<uint16_t>(slot.serial + 1 == 0 ? 1 : slot.serial + 1);
  slot.live = true;
  slot.element = element;
  slot.level = level;
  return (static_cast<uint32_t>(slot.serial) << 16) | index;
}

void FreeHandle(uiXuiHandle handle) {
  State& state = Runtime();
  const uint32_t index = handle & 0xFFFFu;
  if (index == 0 || index >= state.slots.size()) {
    return;
  }
  Slot& slot = state.slots[index];
  slot.live = false;
  slot.element = nullptr;
  state.freeSlots.push_back(index);
}

// A control's own source text and image: kept as the game sets them (uiSetText sends XM_SET_SOURCE_TEXT) and given to
// the presenters of its visual, which ask for them as they draw. Only the first source (index 0) is the control's; the
// others are its class's (a list's items, a button's images), which answers before this. Its enable state is set and
// read the same way (XuiControlSetEnable sends XM_SET_ENABLESTATE).
bool SourceMessage(Element* element, uiXuiMessage_s* msg) {
  switch (msg->id) {
    case kXmSetSourceText: {
      const auto* data = static_cast<const uiXuiSourceTextData_s*>(msg->data.get());
      if (data->isItemData != 0 || data->index != 0) {
        return false;
      }
      const auto* text = static_cast<const char16_t*>(data->text.get());
      element->text = text != nullptr ? std::u16string(text) : std::u16string();
      return true;
    }
    case kXmGetSourceText: {
      auto* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
      if (data->index != 0) {
        return false;
      }
      data->text = element->text.c_str();
      return true;
    }
    case kXmSetSourceImage: {
      // An image path, or a brush (a texture the game made, XuiControlSetImageBrush) in its place.
      const auto* data = static_cast<const uiXuiSourceImage_s*>(msg->data.get());
      if (data->index != 0) {
        return false;
      }
      element->imagePath = data->path.get() != nullptr ? data->path.get() : u"";
      element->imageBrush = data->path.get() != nullptr ? 0 : data->brush;
      return true;
    }
    case kXmGetSourceImage: {
      auto* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
      if (data->index != 0) {
        return false;
      }
      data->image = element->imagePath.c_str();
      data->brush = element->imageBrush;
      return true;
    }
    case kXmGetEnablestate:
      *static_cast<uint32_t*>(msg->data.get()) = element->enabled ? 1u : 0u;
      return true;
    case kXmSetEnablestate:
      element->enabled = *static_cast<const uint32_t*>(msg->data.get()) != 0;
      PlayControlVisual(element, ControlVisualCause::kRefresh);
      return true;
    default:
      return false;
  }
}

// A control's focus gained or lost told to its parents (XuiControlElement::ObjectProc 826C0AB8, XuiNotifySetFocus
// 826D52D8 and XuiNotifyKillFocus 826D5298): XM_NOTIFY with XN_SETFOCUS or XN_KILLFOCUS from the control, its block the
// element the focus came from or went to, bubbled from the control's parent.
void NotifyFocusChanged(Element* control, const uiXuiMessage_s* focus) {
  if (control->parent == nullptr) {
    return;
  }
  uiXuiHandle other = focus->data != nullptr ? *static_cast<const uiXuiHandle*>(focus->data.get()) : 0;
  uiXuiNotify_s notify{};
  notify.action = focus->id == kXmSetFocus ? kXuiNotifySetFocus : kXuiNotifyKillFocus;
  notify.source = control->Outer();
  notify.extra = &other;
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, kXmNotify);
  msg.data = &notify;
  msg.dataSize = sizeof(notify);
  Bubble(control->parent, &msg);
}

// The built in classes' answers to the messages XUI's own objects handled for the game: an element passes a render on
// to its children (a class that handled it drew itself and them, or chose not to); a control that is not a scene
// wants the focus while it is enabled and shown (a scene passes the question on to its children); a scene keeps its
// back scene and plays its transitions on its own timeline (SceneTransitionMessage); an element is shown or hidden and
// tells which it is; a control keeps its sources (SourceMessage).
int32_t BuiltInProc(Element* element, const Level& level, uiXuiMessage_s* msg) {
  const std::u16string& name = level.xuiClass->name;
  if ((msg->id == kXmRender || msg->id == kXmPreRender) && name == u"XuiElement") {
    // A hidden element draws nothing, also when the render is sent to it directly, as the UI system sends it to each
    // scene it holds (Xui::XuiElement::ObjectProc 826BBC88 tests its show bit first).
    if (element->shown) {
      RenderElement(element, msg);
    }
    return kXuiOk;
  }
  if ((msg->id == kXmSetShowstate || msg->id == kXmGetShowstate) && name == u"XuiElement") {
    uint32_t* shown = static_cast<uint32_t*>(msg->data.get());
    if (msg->id == kXmSetShowstate) {
      element->shown = *shown != 0;
    } else {
      *shown = element->shown ? 1u : 0u;
    }
    msg->handled = 1;
    return kXuiOk;
  }
  // XUI's list, its items and its scroll ends (ui_lists.cpp) answer before the control below them; a control finds the
  // item control of a list item among its children and moves a list's focus with the pad.
  if (name == u"XuiList") {
    ListMessage(element, msg);
    return kXuiOk;
  }
  if (name == u"XuiListItem") {
    ListItemMessage(element, msg);
    return kXuiOk;
  }
  if (name == u"XuiScrollEnd") {
    ScrollEndMessage(element, msg);
    return kXuiOk;
  }
  if (name == u"XuiTabScene" && TabSceneMessage(element, msg)) {
    return kXuiOk;
  }
  if (name == u"XuiControl" && ControlListMessage(element, msg)) {
    return kXuiOk;
  }
  // A control's visual shows the focus coming and going (XuiControlElement::ObjectProc 826C0AB8, through
  // XuiControlPlayVisualOnFocusChanging); the message goes on to whoever else answers it.
  if ((msg->id == kXmSetFocus || msg->id == kXmKillFocus) && name == u"XuiControl" && element->scene == nullptr) {
    PlayControlVisual(element, msg->id == kXmSetFocus ? ControlVisualCause::kFocusGained : ControlVisualCause::kFocusLost);
    NotifyFocusChanged(element, msg);
  }
  if (msg->id == kXmGetFocusable && name == u"XuiControl" && element->scene == nullptr) {
    *static_cast<uint32_t*>(msg->data.get()) = element->enabled && element->shown ? 1u : 0u;
    msg->handled = 1;
    return kXuiOk;
  }
  if ((name == u"XuiHtmlControl" && HtmlControlMessage(element, msg)) || (name == u"XuiHtmlElement" && HtmlElementMessage(element, msg))) {
    msg->handled = 1;
    return kXuiOk;
  }
  if (name == u"XuiControl" && SourceMessage(element, msg)) {
    msg->handled = 1;
    return kXuiOk;
  }
  if (element->scene == nullptr || name != u"XuiScene") {
    return kXuiOk;
  }
  if (msg->id == kXmNotify && msg->data != nullptr) {
    SceneNotifyFocus(element, *static_cast<const uiXuiNotify_s*>(msg->data.get()));
  }
  switch (msg->id) {
    case kXmGetBackScene:
      *static_cast<uint32_t*>(msg->data.get()) = element->scene->backScene;
      msg->handled = 1;
      break;
    case kXmSetFocus:
      msg->handled = 1;
      SceneSetFocus(element);
      break;
    case kXmSetBackScene: {
      uint32_t* data = static_cast<uint32_t*>(msg->data.get());
      element->scene->backScene = data[0];
      data[1] = 0;
      msg->handled = 1;
      break;
    }
    default:
      SceneTransitionMessage(element, msg);
      break;
  }
  return kXuiOk;
}

// The element freed: its children destroyed, unlinked, every instance given back to its class, every handle freed.
// The children are found again by their handles before each is destroyed (a child's destroy handler may destroy its
// siblings); a message one of them bubbles while it goes (a list's selection emptied) locks this element, whose release
// must not free it a second time. A child that a message still holds (a lock further up the stack) outlives the destroy, marked, and is
// freed when its last lock ends: it no longer points at this element, which is gone by then.
void Free(Element* element) {
  element->freeing = true;
  std::vector<uiXuiHandle> children;
  children.reserve(element->children.size());
  for (const Element* child : element->children) {
    children.push_back(child->Outer());
  }
  for (const uiXuiHandle handle : children) {
    Destroy(ElementOf(handle));
    if (Element* survivor = ElementOf(handle); survivor != nullptr && survivor->parent == element) {
      survivor->parent = nullptr;
    }
  }
  Unlink(element);
  ForgetFocus(element);
  if (element->timeline != nullptr) {
    TimelinesForget(element->timeline.get());
  }
  for (auto level = element->levels.rbegin(); level != element->levels.rend(); ++level) {
    if (level->instance != nullptr && level->xuiClass->destroyInstance != nullptr) {
      level->xuiClass->destroyInstance(level->instance);
    }
    level->instance = nullptr;
    FreeHandle(level->handle);
  }
  delete element;
}

}  // namespace

Element* ElementOf(uiXuiHandle handle) {
  const Level* level = LevelOf(handle);
  if (level == nullptr) {
    return nullptr;
  }
  return Runtime().slots[handle & 0xFFFFu].element;
}

uiXuiHandle HandleOfObject(const void* object) {
  if (object == nullptr) {
    return 0;
  }
  for (const Slot& slot : Runtime().slots) {
    const Element* const element = slot.element;
    if (!slot.live || element == nullptr) {
      continue;
    }
    const Level& level = element->levels[slot.level];
    if (level.instance == object) {
      return level.handle;
    }
    if (element != object) {
      continue;
    }
    for (auto at = element->levels.rbegin(); at != element->levels.rend(); ++at) {
      if (at->xuiClass->builtIn) {
        return at->handle;
      }
    }
  }
  return 0;
}

const Level* LevelOf(uiXuiHandle handle) {
  State& state = Runtime();
  const uint32_t index = handle & 0xFFFFu;
  if (handle == 0 || index >= state.slots.size()) {
    return nullptr;
  }
  const Slot& slot = state.slots[index];
  if (!slot.live || slot.serial != (handle >> 16) || slot.element == nullptr) {
    return nullptr;
  }
  return &slot.element->levels[slot.level];
}

bool IsA(const uiXuiClass_s* xuiClass, const uiXuiClass_s* base) {
  for (const uiXuiClass_s* at = xuiClass; at != nullptr; at = at->base) {
    if (at == base) {
      return true;
    }
  }
  return false;
}

bool ElementIsA(const Element* element, const uiXuiClass_s* base) {
  return element != nullptr && base != nullptr && IsA(element->Class(), base);
}

uiXuiClass_s* BuiltIn(BuiltInKind kind) {
  State& state = Runtime();
  MakeBuiltIns(state);
  return state.classes[static_cast<size_t>(kind)].get();
}

Element* CreateElement(uiXuiClass_s* xuiClass) {
  std::vector<uiXuiClass_s*> chain;
  for (uiXuiClass_s* at = xuiClass; at != nullptr; at = at->base) {
    chain.push_back(at);
  }
  std::reverse(chain.begin(), chain.end());
  Element* element = new Element();
  element->levels.resize(chain.size());
  for (uint32_t index = 0; index < chain.size(); ++index) {
    element->levels[index].xuiClass = chain[index];
    element->levels[index].handle = NewHandle(element, index);
  }
  SceneStateMake(element);
  // Each class of the chain makes its instance, the base first; the instance is told the outer handle, the one the
  // game keeps.
  const uiXuiHandle outer = element->Outer();
  for (Level& level : element->levels) {
    if (level.xuiClass->createInstance == nullptr) {
      continue;
    }
    void* instance = nullptr;
    if (level.xuiClass->createInstance(outer, &instance) < 0 || instance == nullptr) {
      Free(element);
      return nullptr;
    }
    level.instance = instance;
  }
  return element;
}

Lock::Lock(Element* element) : element_(element) {
  element_->locks += 1;
}

Lock::~Lock() {
  element_->locks -= 1;
  if (element_->locks == 0 && element_->destroyMarked && !element_->freeing) {
    Free(element_);
  }
}

int32_t Send(Element* element, uiXuiMessage_s* msg) {
  if (element == nullptr || msg == nullptr) {
    return kXuiInvalidArg;
  }
  const Lock lock(element);
  const uiXuiHandle outer = element->Outer();
  int32_t result = kXuiOk;
  for (auto level = element->levels.rbegin(); level != element->levels.rend(); ++level) {
    if (level->xuiClass->objectProc != nullptr) {
      if (level->instance == nullptr) {
        continue;
      }
      result = level->xuiClass->objectProc(outer, msg, level->instance);
    } else {
      result = BuiltInProc(element, *level, msg);
    }
    if (msg->handled != 0 || result < 0) {
      return result;
    }
  }
  return result;
}

// Every element of the chain is held while the message climbs it: a handler may destroy one of them (a scene closing
// as its transition ends), which must not free it while the climb still reads it; the climb stops at a destroyed one.
int32_t Bubble(Element* element, uiXuiMessage_s* msg) {
  std::deque<Lock> held;
  std::vector<Element*> chain;
  for (Element* at = element; at != nullptr; at = at->parent) {
    held.emplace_back(at);
    chain.push_back(at);
  }
  int32_t result = kXuiOk;
  for (Element* at : chain) {
    if (msg->handled != 0 || at->destroyMarked) {
      break;
    }
    result = Send(at, msg);
  }
  return result;
}

void Destroy(Element* element) {
  if (element == nullptr || element->destroyMarked) {
    return;
  }
  {
    const Lock lock(element);
    uiXuiMessage_s msg{};
    uiXuiMessageInit(&msg, kXmDestroy);
    if (Send(element, &msg) < 0) {
      return;
    }
    element->destroyMarked = true;
  }
  // The lock's end freed it when nothing else held it.
}

void AddChild(Element* parent, Element* child, Element* before) {
  Unlink(child);
  child->parent = parent;
  auto& siblings = parent->children;
  const size_t at = before != nullptr && before->parent == parent ? before->siblingIndex : siblings.size();
  siblings.insert(siblings.begin() + static_cast<ptrdiff_t>(at), child);
  NumberSiblings(siblings, at);
}

void Unlink(Element* element) {
  Element* parent = element->parent;
  if (parent == nullptr) {
    return;
  }
  auto& siblings = parent->children;
  const size_t at = element->siblingIndex;
  siblings.erase(siblings.begin() + static_cast<ptrdiff_t>(at));
  NumberSiblings(siblings, at);
  element->parent = nullptr;
}

void SetValue(Element* element, std::u16string_view name, const uiXuiPropValue_s& value) {
  NamedValue* entry = nullptr;
  for (NamedValue& existing : element->values) {
    if (existing.name == name) {
      entry = &existing;
    }
  }
  if (entry == nullptr) {
    element->values.push_back(NamedValue{std::u16string(name), {}, {}});
    entry = &element->values.back();
  }
  entry->value = value;
  if (value.type == kXuiPropTypeString) {
    entry->text = value.text != nullptr ? std::u16string(value.text) : std::u16string();
  }
  // Point every string at its own characters again (the vector may have moved them).
  for (NamedValue& existing : element->values) {
    if (existing.value.type == kXuiPropTypeString) {
      existing.value.text = existing.text.c_str();
    }
  }
}

const NamedValue* FindValue(const Element* element, std::u16string_view name) {
  for (const NamedValue& existing : element->values) {
    if (existing.name == name) {
      return &existing;
    }
  }
  return nullptr;
}

std::u16string ToU16(std::string_view text) {
  std::u16string wide;
  wide.reserve(text.size());
  for (size_t at = 0; at < text.size();) {
    const auto byte = static_cast<uint8_t>(text[at]);
    uint32_t code = byte;
    size_t extra = 0;
    if (byte >= 0xF0) {
      code = byte & 0x07u;
      extra = 3;
    } else if (byte >= 0xE0) {
      code = byte & 0x0Fu;
      extra = 2;
    } else if (byte >= 0xC0) {
      code = byte & 0x1Fu;
      extra = 1;
    }
    ++at;
    for (size_t i = 0; i < extra && at < text.size(); ++i, ++at) {
      code = (code << 6) | (static_cast<uint8_t>(text[at]) & 0x3Fu);
    }
    if (code >= 0x10000u) {
      code -= 0x10000u;
      wide.push_back(static_cast<char16_t>(0xD800u + (code >> 10)));
      wide.push_back(static_cast<char16_t>(0xDC00u + (code & 0x3FFu)));
    } else {
      wide.push_back(static_cast<char16_t>(code));
    }
  }
  return wide;
}

std::string ToNarrow(std::u16string_view text) {
  std::string narrow;
  narrow.reserve(text.size());
  for (const char16_t c : text) {
    narrow.push_back(c < 0x80 ? static_cast<char>(c) : '?');
  }
  return narrow;
}

size_t Length(const char16_t* text) {
  size_t length = 0;
  while (text != nullptr && text[length] != 0) {
    ++length;
  }
  return length;
}

}  // namespace runtime

using namespace runtime;

// ---------------------------------------------------------------------------------------------------------------------
// Classes
// ---------------------------------------------------------------------------------------------------------------------

// XuiRegisterClass(info, out): a class of the game on a registered base. E_INVALIDARG without a name, a base that is
// not registered or a name already taken.
int32_t uiXuiRegisterClass(const uiXuiClassInfo_s* info, uiXuiClass_s** out) {
  if (out != nullptr) {
    *out = nullptr;
  }
  if (info == nullptr || info->name == nullptr || info->name[0] == 0) {
    return kXuiInvalidArg;
  }
  State& state = Runtime();
  MakeBuiltIns(state);
  if (state.classByName.contains(info->name)) {
    return kXuiInvalidArg;
  }
  uiXuiClass_s* base = nullptr;
  if (info->baseName != nullptr && info->baseName[0] != 0) {
    base = FindByName(info->baseName);
    if (base == nullptr) {
      platform::LogWarn("ui: class {} not registered: its base {} is not known", ToNarrow(info->name), ToNarrow(info->baseName));
      return kXuiInvalidArg;
    }
  }
  auto xuiClass = std::make_unique<uiXuiClass_s>();
  xuiClass->name = info->name;
  xuiClass->baseName = info->baseName != nullptr ? info->baseName : u"";
  xuiClass->base = base;
  xuiClass->depth = base != nullptr ? base->depth + 1 : 0;
  xuiClass->objectProc = info->objectProc;
  xuiClass->createInstance = info->createInstance;
  xuiClass->destroyInstance = info->destroyInstance;
  if (info->propDefs != nullptr) {
    xuiClass->props.assign(info->propDefs, info->propDefs + info->propCount);
  }
  uiXuiClass_s* registered = xuiClass.get();
  state.classByName[registered->name] = registered;
  state.classes.push_back(std::move(xuiClass));
  if (out != nullptr) {
    *out = registered;
  }
  return kXuiOk;
}

// XuiUnregisterClass(name): the class forgotten by name (its record stays, so objects of it still answer). E_INVALIDARG
// for a name not registered or a built in class.
int32_t uiXuiUnregisterClass(const char16_t* name) {
  if (name == nullptr) {
    return kXuiInvalidArg;
  }
  State& state = Runtime();
  const auto found = state.classByName.find(name);
  if (found == state.classByName.end() || found->second->builtIn) {
    return kXuiInvalidArg;
  }
  state.classByName.erase(found);
  return kXuiOk;
}

uiXuiClass_s* uiXuiFindClass(const char16_t* name) {
  return name != nullptr ? FindByName(name) : nullptr;
}

uiXuiClass_s* uiXuiClassGetBase(const uiXuiClass_s* xuiClass) {
  return xuiClass != nullptr ? xuiClass->base : nullptr;
}

uiXuiClass_s* uiXuiGetObjectClass(uiXuiHandle object) {
  const Level* level = LevelOf(object);
  return level != nullptr ? level->xuiClass : nullptr;
}

uiXuiClass_s* uiXuiElementClass() {
  return BuiltIn(BuiltInKind::kElement);
}

uiXuiClass_s* uiXuiTabSceneClass() {
  return BuiltIn(BuiltInKind::kTabScene);
}

uiXuiClass_s* uiXuiSceneClass() {
  return BuiltIn(BuiltInKind::kScene);
}

uiXuiClass_s* uiXuiControlClass() {
  return BuiltIn(BuiltInKind::kControl);
}

uiXuiClass_s* uiXuiTextElementClass() {
  return BuiltIn(BuiltInKind::kText);
}

// ---------------------------------------------------------------------------------------------------------------------
// Objects
// ---------------------------------------------------------------------------------------------------------------------

// XuiDynamicCast(handle, class): the handle of the object's level of that class, 0 when it is not one.
uiXuiHandle uiXuiDynamicCast(uiXuiHandle handle, const uiXuiClass_s* xuiClass) {
  Element* element = ElementOf(handle);
  if (element == nullptr || xuiClass == nullptr) {
    return 0;
  }
  for (const Level& level : element->levels) {
    if (level.xuiClass == xuiClass) {
      return level.handle;
    }
  }
  return 0;
}

// The handle of an object XuiObjectFromHandle gave (the guest reads it from the object itself): the level whose instance
// it is, or for a built in class's object (its element) the element's outermost built in level. 0 for an object the
// table does not hold.
uiXuiHandle uiXuiObjectGetHandle(const uiXuiObject_s* object) {
  return HandleOfObject(object);
}

// XuiObjectFromHandle(handle, out): the level's instance: the game class's own, or the element for a built in class.
// kBadHandle for a stale handle, E_INVALIDARG without out.
int32_t uiXuiObjectFromHandle(uiXuiHandle handle, void** object) {
  if (object == nullptr) {
    return kXuiInvalidArg;
  }
  *object = nullptr;
  const Level* level = LevelOf(handle);
  if (level == nullptr) {
    return kBadHandle;
  }
  void* instance = level->xuiClass->builtIn ? static_cast<void*>(ElementOf(handle)) : level->instance;
  if (instance == nullptr) {
    return kBadHandle;
  }
  *object = instance;
  return kXuiOk;
}

// The guest looks the class and its base up by name on the first call into statics of the caller that nothing else
// reads; the object is XuiObjectFromHandle's whatever its class, so natively only that remains.
uiXuiObject_s* uiXuiObjectFromHandleOfClass(uiXuiHandle handle, [[maybe_unused]] const char16_t* className, [[maybe_unused]] const char16_t* baseClassName) {
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<uiXuiObject_s*>(object);
}

int32_t uiXuiHandleIsValid(uiXuiHandle handle) {
  return LevelOf(handle) != nullptr ? 1 : 0;
}

uiXuiHandle uiXuiGetOuter(uiXuiHandle handle) {
  const Element* element = ElementOf(handle);
  return element != nullptr ? element->Outer() : 0;
}

// XuiCreateObject(className, out): an object of a registered class, every level's instance made. E_INVALIDARG for a
// class not registered, E_OUTOFMEMORY when an instance could not be made.
int32_t uiXuiCreateObject(const char16_t* className, uiXuiHandle* out) {
  if (out == nullptr) {
    return kXuiInvalidArg;
  }
  *out = 0;
  uiXuiClass_s* xuiClass = className != nullptr ? FindByName(className) : nullptr;
  if (xuiClass == nullptr) {
    return kXuiInvalidArg;
  }
  Element* element = CreateElement(xuiClass);
  if (element == nullptr) {
    return kXuiOutOfMemory;
  }
  *out = element->Outer();
  return kXuiOk;
}

// XuiDestroyObject(handle): XM_DESTROY sent, then the object, its children and its instances let go (once the messages
// it is handling have ended).
void uiXuiDestroyObject(uiXuiHandle object) {
  Destroy(ElementOf(object));
}

// ---------------------------------------------------------------------------------------------------------------------
// Messages and timers
// ---------------------------------------------------------------------------------------------------------------------

// XuiMessage(msg, id): a message of its own size, not handled, without data.
void uiXuiMessageInit(uiXuiMessage_s* msg, uint32_t id) {
  msg->size = sizeof(uiXuiMessage_s);
  msg->id = id;
  msg->handled = 0;
  msg->dataSize = 0;
  msg->data = nullptr;
}

// XuiMessageExtra(msg, data, size): the message's data block, cleared.
void uiXuiMessageExtra(uiXuiMessage_s* msg, void* data, uint32_t size) {
  msg->data = data;
  msg->dataSize = size;
  if (data != nullptr && size != 0) {
    std::memset(data, 0, size);
  }
}

// XuiSendMessage(handle, msg): the message through the object's chain, the outer class first. kBadHandle for a stale
// handle.
int32_t uiXuiSendMessage(uiXuiHandle object, uiXuiMessage_s* msg) {
  Element* element = ElementOf(object);
  if (element == nullptr) {
    return kBadHandle;
  }
  return Send(element, msg);
}

// XuiBroadcastMessage(handle, msg): the message to the object and every element under it, parents first.
int32_t uiXuiBroadcastMessage(uiXuiHandle object, uiXuiMessage_s* msg) {
  Element* element = ElementOf(object);
  if (element == nullptr) {
    return kBadHandle;
  }
  std::vector<uiXuiHandle> pending{element->Outer()};
  while (!pending.empty()) {
    const uiXuiHandle handle = pending.back();
    pending.pop_back();
    Element* at = ElementOf(handle);
    if (at == nullptr) {
      continue;
    }
    msg->handled = 0;
    Send(at, msg);
    for (auto child = at->children.rbegin(); child != at->children.rend(); ++child) {
      pending.push_back((*child)->Outer());
    }
  }
  return kXuiOk;
}

// XuiSetTimer(object, id, milliseconds): the object gets XM_TIMER with the id every period (a timer of the same object
// and id is set again).
int32_t uiXuiSetTimer(uiXuiHandle object, uint32_t id, uint32_t milliseconds) {
  if (ElementOf(object) == nullptr) {
    return kBadHandle;
  }
  State& state = Runtime();
  const uint64_t now = platform::GameNow();
  for (State::Timer& timer : state.timers) {
    if (!timer.removed && timer.object == object && timer.id == id) {
      timer.milliseconds = milliseconds;
      timer.last = now;
      return kXuiOk;
    }
  }
  state.timers.push_back(State::Timer{object, id, milliseconds, now, false});
  return kXuiOk;
}

// XuiTimersRun(): every timer whose period has gone by sends its XM_TIMER; the timers of objects gone are dropped.
void uiXuiTimersRun() {
  State& state = Runtime();
  const uint64_t now = platform::GameNow();
  for (size_t index = 0; index < state.timers.size(); ++index) {
    State::Timer timer = state.timers[index];
    Element* element = ElementOf(timer.object);
    if (element == nullptr) {
      state.timers[index].removed = true;
      continue;
    }
    if (timer.removed || (now - timer.last) / 1000000u < timer.milliseconds) {
      continue;
    }
    state.timers[index].last = now;
    uiXuiMessage_s msg{};
    uint32_t data = 0;
    uiXuiMessageInit(&msg, kXmTimer);
    uiXuiMessageExtra(&msg, &data, sizeof(data));
    data = timer.id;
    Send(element, &msg);
  }
  std::erase_if(state.timers, [](const State::Timer& timer) { return timer.removed; });
}

// XuiKillTimer(object, id): the object's timer of that id sends nothing more (dropped at the next run).
void runtime::KillTimer(uiXuiHandle object, uint32_t id) {
  for (State::Timer& timer : Runtime().timers) {
    if (timer.object == object && timer.id == id) {
      timer.removed = true;
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Properties
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A registered class's property of the object by id (the classes of its chain searched, the outer first), with the
// instance it is a field of.
const uiXuiPropDef_s* FindProp(Element* element, uint32_t id, void** instance) {
  for (auto level = element->levels.rbegin(); level != element->levels.rend(); ++level) {
    for (const uiXuiPropDef_s& def : level->xuiClass->props) {
      if (def.id == id) {
        *instance = level->instance;
        return &def;
      }
    }
  }
  return nullptr;
}

// The ids the runtime gives the names it keeps as values: above every registered class's own ids.
constexpr uint32_t kValueIdBase = 0x10000u;

// The properties of XUI's own classes the runtime keeps as element fields, by an id of their own above the values'.
constexpr uint32_t kPropVisual = 0xFFFF0001u;  // XuiControl's Visual: the name of the skin visual it shows

// The style properties of XUI's text classes (XuiText, XuiTextPresenter) the runtime keeps as named values, the scene
// data's way (ui_text.cpp reads them): an id of their own each, so a text the game made itself (XuiCreateObject) can be
// given a colour, a size and a style as a text of a scene file has them. A value not set yet reads as empty.
constexpr std::u16string_view kTextStyleProps[] = {u"TextColor", u"PointSize", u"TextStyle", u"LineSpacingAdjust"};
constexpr uint32_t kPropTextStyleFirst = 0xFFFF0100u;

bool IsText(Element* element) {
  return ElementIsA(element, BuiltIn(BuiltInKind::kText)) || ElementIsA(element, BuiltIn(BuiltInKind::kTextPresenter));
}

// The name of a text style property's id, empty for another id.
std::u16string_view TextStylePropName(uint32_t id) {
  const uint32_t index = id - kPropTextStyleFirst;
  return index < std::size(kTextStyleProps) ? kTextStyleProps[index] : std::u16string_view();
}

// A built in property of the element by name (the classes' own and the values come first): its id, 0 for none.
uint32_t BuiltInPropId(Element* element, std::u16string_view name) {
  if (name == u"Visual" && ElementIsA(element, BuiltIn(BuiltInKind::kControl))) {
    return kPropVisual;
  }
  if (IsText(element)) {
    for (uint32_t index = 0; index < std::size(kTextStyleProps); ++index) {
      if (name == kTextStyleProps[index]) {
        return kPropTextStyleFirst + index;
      }
    }
  }
  return 0;
}

}  // namespace

// XuiObjectGetPropertyId(object, name, id): a registered class's property by name, one of the element's named values,
// or a property of XUI's own classes the runtime keeps (a control's Visual, a text's style). kNotFound for none.
int32_t uiXuiObjectGetPropertyId(uiXuiHandle object, const char16_t* name, uint32_t* id) {
  Element* element = ElementOf(object);
  if (element == nullptr || name == nullptr || id == nullptr) {
    return element == nullptr ? kBadHandle : kXuiInvalidArg;
  }
  for (auto level = element->levels.rbegin(); level != element->levels.rend(); ++level) {
    for (const uiXuiPropDef_s& def : level->xuiClass->props) {
      if (def.name != nullptr && std::u16string_view(def.name) == name) {
        *id = def.id;
        return kXuiOk;
      }
    }
  }
  for (size_t index = 0; index < element->values.size(); ++index) {
    if (element->values[index].name == name) {
      *id = kValueIdBase + static_cast<uint32_t>(index);
      return kXuiOk;
    }
  }
  if (const uint32_t builtIn = BuiltInPropId(element, name)) {
    *id = builtIn;
    return kXuiOk;
  }
  return kNotFound;
}

// XuiObjectGetProperty(object, id, index, value): through the property's getter, its field, or the named value.
int32_t uiXuiObjectGetProperty(uiXuiHandle object, uint32_t id, [[maybe_unused]] uint32_t index, uiXuiPropValue_s* value) {
  Element* element = ElementOf(object);
  if (element == nullptr || value == nullptr) {
    return element == nullptr ? kBadHandle : kXuiInvalidArg;
  }
  if (id == kPropVisual) {
    uiXuiPropValueSetString(value, element->visualName.c_str());
    return kXuiOk;
  }
  if (const std::u16string_view style = TextStylePropName(id); !style.empty()) {
    const NamedValue* stored = FindValue(element, style);
    *value = {};
    if (stored != nullptr) {
      *value = stored->value;
    }
    return kXuiOk;
  }
  if (id >= kValueIdBase) {
    const uint32_t at = id - kValueIdBase;
    if (at >= element->values.size()) {
      return kNotFound;
    }
    // The caller owns what it gets (it clears the value afterwards), so a string is a copy.
    const uiXuiPropValue_s& stored = element->values[at].value;
    *value = stored;
    if (stored.type == kXuiPropTypeString) {
      value->text = nullptr;
      uiXuiPropValueSetString(value, stored.text);
    }
    return kXuiOk;
  }
  void* instance = nullptr;
  const uiXuiPropDef_s* def = FindProp(element, id, &instance);
  if (def == nullptr) {
    return kNotFound;
  }
  if (def->getter != nullptr) {
    return def->getter(id, object, value);
  }
  if (instance == nullptr) {
    return kNotFound;
  }
  *value = {};
  value->type = def->type;
  const auto* field = static_cast<const uint8_t*>(instance) + def->offset;
  if (def->type == kXuiPropTypeString) {
    const char16_t* text = nullptr;
    std::memcpy(&text, field, sizeof(text));
    uiXuiPropValueSetString(value, text);
  } else {
    std::memcpy(&value->value, field, sizeof(value->value));
  }
  return kXuiOk;
}

// XuiObjectSetProperty(object, id, index, value): through the property's setter, into its field, or as a named value.
int32_t uiXuiObjectSetProperty(uiXuiHandle object, uint32_t id, [[maybe_unused]] uint32_t index, const uiXuiPropValue_s* value) {
  Element* element = ElementOf(object);
  if (element == nullptr || value == nullptr) {
    return element == nullptr ? kBadHandle : kXuiInvalidArg;
  }
  if (id == kPropVisual) {
    SetVisual(element, value->type == kXuiPropTypeString && value->text != nullptr ? std::u16string_view(value->text) : std::u16string_view());
    return kXuiOk;
  }
  if (const std::u16string_view style = TextStylePropName(id); !style.empty()) {
    SetValue(element, style, *value);
    return kXuiOk;
  }
  if (id >= kValueIdBase) {
    const uint32_t at = id - kValueIdBase;
    if (at >= element->values.size()) {
      return kNotFound;
    }
    const std::u16string name = element->values[at].name;
    SetValue(element, name, *value);
    return kXuiOk;
  }
  void* instance = nullptr;
  const uiXuiPropDef_s* def = FindProp(element, id, &instance);
  if (def == nullptr) {
    return kNotFound;
  }
  if (def->setter != nullptr) {
    // A setter may keep a string it is given (the button keeps its image paths and frees them with XMemFree), so it
    // gets a copy of its own.
    if (value->type == kXuiPropTypeString) {
      uiXuiPropValue_s copy{};
      uiXuiPropValueSetString(&copy, value->text);
      return def->setter(id, object, &copy);
    }
    return def->setter(id, object, value);
  }
  if (instance == nullptr) {
    return kNotFound;
  }
  auto* field = static_cast<uint8_t*>(instance) + def->offset;
  if (def->type == kXuiPropTypeString) {
    uiXuiPropValue_s copy{};
    uiXuiPropValueSetString(&copy, value->text);
    std::memcpy(field, &copy.text, sizeof(copy.text));
  } else {
    std::memcpy(field, &value->value, sizeof(value->value));
  }
  return kXuiOk;
}

// XuiPropValueFromString(text, type, value): a value of the type read from text (a bool is "true" or a number not 0).
int32_t uiXuiPropValueFromString(const char16_t* text, uint32_t type, uiXuiPropValue_s* value) {
  if (text == nullptr || value == nullptr) {
    return kXuiInvalidArg;
  }
  uiXuiPropValueClear(value);
  value->type = type;
  const std::string narrow = ToNarrow(text);
  switch (type) {
    case kXuiPropTypeString:
      uiXuiPropValueSetString(value, text);
      return kXuiOk;
    case kXuiPropTypeBool:
      value->value = narrow == "true" || narrow == "TRUE" || (narrow != "false" && narrow != "FALSE" && std::strtol(narrow.c_str(), nullptr, 0) != 0) ? 1u : 0u;
      return kXuiOk;
    case kXuiPropTypeInteger:
      value->value = static_cast<uint32_t>(std::strtol(narrow.c_str(), nullptr, 0));
      return kXuiOk;
    default:
      value->floatValue = std::strtof(narrow.c_str(), nullptr);
      value->value = static_cast<uint32_t>(std::strtoul(narrow.c_str(), nullptr, 0));
      return kXuiOk;
  }
}

// XuiPropValueSetString(value, text): a string value holding its own copy of the text.
void uiXuiPropValueSetString(uiXuiPropValue_s* value, const char16_t* text) {
  uiXuiPropValueClear(value);
  value->type = kXuiPropTypeString;
  const size_t length = Length(text);
  char16_t* copy = new char16_t[length + 1];
  std::memcpy(copy, text != nullptr ? text : u"", length * sizeof(char16_t));
  copy[length] = 0;
  value->text = copy;
}

// XuiPropValueClear(value): a string value's copy let go; the value emptied.
void uiXuiPropValueClear(uiXuiPropValue_s* value) {
  if (value->type == kXuiPropTypeString && value->text != nullptr) {
    delete[] value->text;
  }
  *value = {};
}

const uiXuiPropValue_s* uiXuiDefaultEmptyString() {
  static const uiXuiPropValue_s value{kXuiPropTypeString, 0, 0.0f, u""};
  return &value;
}

const uiXuiPropValue_s* uiXuiDefaultFalse() {
  static const uiXuiPropValue_s value{kXuiPropTypeBool, 0, 0.0f, nullptr};
  return &value;
}

// XMemFree of a string the UI handed over: the strings this runtime hands out are its own copies (new[]).
void uiXuiMemFree(const void* memory) {
  delete[] static_cast<const char16_t*>(memory);
}

}  // namespace detip::native::ui

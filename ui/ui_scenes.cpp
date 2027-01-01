// ui, scenes: XuiSceneCreate (a scene's tree from its installed json, or its root class alone while the scene is
// not installed) and the scene navigation and transitions, as XUI did them (XuiSceneCreateEx 826B32F8,
// _XuiSendInitializationNotification 826B14F8, XuiSceneNavigateFirst 826B35A8, NavigateForward 826B37C8, NavigateBack
// 826B39A0, _XuiPlayTransitionOnScene 826B18B0, _XuiCompleteSceneTransition 826B15C0, XuiElementInitUserFocus
// 826B2A38).
//
// A transition first asks the scene (XM_TRANSITION_START). XUI's own scene answers by playing its timeline between the
// named frames of the transition's kind (XuiSceneElement::OnTransitionStart, 826C2530: TransTo1 to EndTransTo1 and the
// like) and holds the transition until that range ends (XM_TIMELINE_END, message 15, from its own timeline) or is
// interrupted (XM_INTERRUPT). A scene without those frames completes at once, as does a transition the scene does not
// hold: XUI would then play a visual of the skin named by the scene (TransTo and the rest), which the runtime does not
// keep yet. At the end XM_TRANSITION_END goes out with the transition's action (a scene navigated away from is unlinked,
// one played back from is destroyed).

#include <algorithm>
#include <string>
#include <unordered_set>

#include "platform/platform_log.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui {

namespace runtime {

namespace {

constexpr int32_t kInitParentFailed = static_cast<int32_t>(0x80300026u);  // a parent change the element refused; init goes on
constexpr uint32_t kUserNone = 254;     // navigate without giving focus
constexpr uint32_t kUserOfFocus = 253;  // the user whose focus is under the parent

constexpr uint32_t kActionPlay = 0;
constexpr uint32_t kActionHide = 1;
constexpr uint32_t kActionDestroy = 2;

Element* AsScene(uiXuiHandle handle) {
  Element* element = ElementOf(handle);
  return element != nullptr && element->scene != nullptr ? element : nullptr;
}

// The user whose focus is on the element or under it (XuiElementTreeGetFocus and XuiElementGetFocusUser), 255 for none.
uint32_t FocusUserUnder(const Element* top) {
  for (uint32_t user = 0; user < 4; ++user) {
    for (const Element* at = UserFocus(user); at != nullptr; at = at->parent) {
      if (at == top) {
        return user;
      }
    }
  }
  return kXuiAnyUser;
}

// XuiSceneSetBackScene through its message (the game's classes may answer it; XUI's scene does otherwise). Nonzero when
// it was refused.
uint32_t SetBackScene(Element* scene, uiXuiHandle back) {
  uiXuiMessage_s msg{};
  uint32_t data[2] = {};
  uiXuiMessageInit(&msg, kXmSetBackScene);
  uiXuiMessageExtra(&msg, data, sizeof(data));
  data[0] = back;
  Send(scene, &msg);
  return data[1];
}

uiXuiHandle GetBackScene(Element* scene) {
  uiXuiMessage_s msg{};
  uint32_t data = 0;
  uiXuiMessageInit(&msg, kXmGetBackScene);
  uiXuiMessageExtra(&msg, &data, sizeof(data));
  Send(scene, &msg);
  return data;
}

// XuiElementInitUserFocus(element, user): the element takes the user's focus when it wants it (XM_GET_FOCUSABLE),
// else the first of its children that takes it; E_FAIL when none does.
int32_t InitUserFocus(Element* element, uint32_t user) {
  uiXuiMessage_s msg{};
  uint32_t wants = 0;
  uiXuiMessageInit(&msg, kXmGetFocusable);
  uiXuiMessageExtra(&msg, &wants, sizeof(wants));
  const int32_t result = Send(element, &msg);
  if (result < 0) {
    return result;
  }
  if (wants != 0) {
    SetUserFocus(element, user);
    return kXuiOk;
  }
  if (msg.handled == 0) {
    std::vector<uiXuiHandle> children;
    for (const Element* child : element->children) {
      children.push_back(child->Outer());
    }
    for (const uiXuiHandle child : children) {
      Element* at = ElementOf(child);
      if (at != nullptr && InitUserFocus(at, user) >= 0) {
        return kXuiOk;
      }
    }
  }
  return kXuiFail;
}

void Broadcast(Element* element, uint32_t id) {
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, id);
  uiXuiBroadcastMessage(element->Outer(), &msg);
}

// _XuiCompleteSceneTransition(scene, type, action): a scene hidden or destroyed at its transition's end is unlinked; the
// scenes of the navigation get their input back once neither has a transition running; XM_TRANSITION_END; a back out
// forgets its back scene; a destroying one destroys the scene.
void CompleteTransition(Element* element, uint32_t type, uint32_t action) {
  const Lock lock(element);
  if (action == kActionHide || action == kActionDestroy) {
    Unlink(element);
  }
  SceneState* scene = element->scene.get();
  if (scene == nullptr) {
    return;
  }
  uiXuiHandle other = scene->navigatingTo;
  uiXuiHandle back = 0;
  if (other == 0) {
    other = GetBackScene(element);
    back = other;
  }
  Element* otherScene = AsScene(other);
  if (other == 0 || otherScene == nullptr || (otherScene->scene->transitionFlags & 3) == 0) {
    element->inputDisabled = false;
    if (Element* to = ElementOf(scene->navigatingTo)) {
      to->inputDisabled = false;
      scene->navigatingTo = 0;
    } else if (Element* from = ElementOf(back)) {
      from->inputDisabled = false;
      if (otherScene != nullptr) {
        otherScene->scene->navigatingTo = 0;
      }
    }
  }
  scene->transitionFlags &= ~1u;
  uiXuiMessage_s msg{};
  uiXuiTransition_s data{};
  uiXuiMessageInit(&msg, kXmTransitionEnd);
  uiXuiMessageExtra(&msg, &data, sizeof(data));
  data.type = type;
  data.action = action;
  Send(element, &msg);
  if (type == kXuiTransitionBackFrom) {
    SetBackScene(element, 0);
  }
  if (action == kActionDestroy) {
    Destroy(element);
  }
}

// _XuiPlayTransitionOnScene(scene, type, action): XM_TRANSITION_START, then the transition's visual played; without one
// (always, natively) the transition completes at once unless the scene asked it to wait (XUI's own scene does while
// its timeline plays the transition's range). E_INVALIDARG for a scene without a parent. 1 when it completed.
int32_t PlayTransition(Element* element, uint32_t type, uint32_t action) {
  if (element == nullptr || element->scene == nullptr) {
    return kBadHandle;
  }
  if (element->parent == nullptr) {
    return kXuiInvalidArg;
  }
  const Lock lock(element);
  SceneState* scene = element->scene.get();
  uiXuiMessage_s msg{};
  uiXuiTransition_s data{};
  uiXuiMessageInit(&msg, kXmTransitionStart);
  uiXuiMessageExtra(&msg, &data, sizeof(data));
  data.type = type;
  data.action = action;
  if (Send(element, &msg) >= 0 && msg.handled != 0 && data.unknown_04 != 0) {
    scene->transitionFlags |= 1u;
    scene->transitionType = type;
    scene->transitionAction = action;
  }
  if ((scene->transitionFlags & 1u) != 1u) {
    CompleteTransition(element, type, action);
    return 1;
  }
  return 0;
}

// XuiSceneElement::OnTransitionStart (826C2530): the scene's timeline played between the transition's named frames, the
// in and back out transitions numbered by the scene's to index (TransTo9, EndTransTo9; TransBackFrom9) and the out and
// back in ones by its from index, else unnumbered (TransTo, EndTransTo) when the numbered ones are not there. With both
// frames the scene takes the message and holds the transition (the data's second word) until the range ends; without,
// its timeline plays from its first frame, looping, and the transition is not held.
void OnTransitionStart(Element* element, uiXuiMessage_s* msg) {
  uiXuiTransition_s* data = static_cast<uiXuiTransition_s*>(msg->data.get());
  const char16_t* first = nullptr;
  const char16_t* last = nullptr;
  uint32_t index = element->scene->toIndex;
  switch (data->type) {
    case kXuiTransitionTo:
      first = u"TransTo";
      last = u"EndTransTo";
      break;
    case kXuiTransitionFrom:
      first = u"TransFrom";
      last = u"EndTransFrom";
      index = element->scene->fromIndex;
      break;
    case kXuiTransitionBackTo:
      first = u"TransBackTo";
      last = u"EndTransBackTo";
      index = element->scene->fromIndex;
      break;
    case kXuiTransitionBackFrom:
      first = u"TransBackFrom";
      last = u"EndTransBackFrom";
      break;
    default:
      return;
  }
  uiXuiTimeline_s* timeline = TimelineOf(element);
  if (timeline == nullptr) {
    return;
  }
  const auto frameOf = [timeline](const std::u16string& name) {
    const int32_t named = FindNamedFrame(timeline, name);
    return named < 0 ? -1 : static_cast<int32_t>(timeline->namedFrames[static_cast<uint32_t>(named)].time);
  };
  const std::u16string number = index != 0 ? ToU16(std::to_string(index)) : std::u16string();
  int32_t start = index != 0 ? frameOf(first + number) : -1;
  int32_t end = index != 0 ? frameOf(last + number) : -1;
  if (start < 0 || end < 0) {
    start = frameOf(first);
    end = frameOf(last);
  }
  if (start < 0 || end < 0) {
    Play(timeline, 0, 0, -1, true);
    return;
  }
  msg->handled = 1;
  Play(timeline, start, start, end, true);
  data->unknown_04 = 1;
}

// XuiSceneElement's end of a held transition: the scene's own timeline reached the end of the transition's range (its
// end message names the scene), so the transition completes.
void OnTimelineEnd(Element* element, const uiXuiMessage_s* msg) {
  SceneState* scene = element->scene.get();
  if ((scene->transitionFlags & 1) == 0 || *static_cast<const uiXuiHandle*>(msg->data.get()) != element->Outer()) {
    return;
  }
  scene->transitionFlags &= ~1u;
  if ((scene->transitionFlags & 2) == 0) {
    CompleteTransition(element, scene->transitionType, scene->transitionAction);
  }
}

// The scenes whose missing data was logged already.
bool FirstMissing(std::u16string_view scenePath) {
  static std::unordered_set<std::u16string> logged;
  return logged.insert(std::u16string(scenePath)).second;
}

}  // namespace

// _XuiSendInitializationNotification(element, parent, initData): the element told its parent (pre order), its children
// initialised, then XM_INIT with the init data (post order; only the scene gets the caller's data).
int32_t SendInitialization(Element* element, uiXuiHandle parent, void* initData) {
  uiXuiMessage_s msg{};
  uint32_t parentData[3] = {};
  uiXuiMessageInit(&msg, kXmParentChanged);
  uiXuiMessageExtra(&msg, parentData, sizeof(parentData));
  parentData[0] = 1;
  parentData[2] = parent;
  int32_t result = Send(element, &msg);
  if (result < 0 && result != kInitParentFailed) {
    return result;
  }
  std::vector<uiXuiHandle> children;
  for (const Element* child : element->children) {
    children.push_back(child->Outer());
  }
  for (const uiXuiHandle child : children) {
    Element* at = ElementOf(child);
    if (at == nullptr) {
      continue;
    }
    result = SendInitialization(at, element->Outer(), nullptr);
    if (result < 0) {
      return result;
    }
  }
  uiXuiInit_s init{};
  init.params = static_cast<uiXuiSceneCreateInit_s*>(initData);
  uiXuiMessageInit(&msg, kXmInit);
  msg.data = &init;
  msg.dataSize = sizeof(init);
  return Send(element, &msg);
}

void SceneStateMake(Element* element) {
  if (ElementIsA(element, BuiltIn(BuiltInKind::kScene))) {
    element->scene = std::make_unique<SceneState>();
  }
}

// XuiSceneElement::ObjectProc's transition messages (826C1990): the start plays the scene's range, its timeline's end
// completes a held transition, an interrupt ends the range at once (XuiSceneElement::OnTransitionInterrupt, 826C2468,
// whose end message completes it).
bool SceneTransitionMessage(Element* element, uiXuiMessage_s* msg) {
  switch (msg->id) {
    case kXmTransitionStart:
      OnTransitionStart(element, msg);
      return true;
    case kXmNamedFrameStart:  // 15, the timeline end (the game's header names the two the wrong way round)
      OnTimelineEnd(element, msg);
      return true;
    case kXmInterrupt:
      msg->handled = 1;
      if ((element->scene->transitionFlags & 1) != 0) {
        EndTimeline(TimelineOf(element));
      }
      return true;
    default:
      return false;
  }
}

// XuiSceneElement::ObjectProc's XM_SET_FOCUS (826C1990): a scene keeps no focus of its own while something under it can
// take it. The focus goes to the element under it that last had it (XUI kept it from the set focus notification its
// children bubbled), else to the element its DefaultFocus path names (Ids by '/' or '.', Xui::GetChildFromPath
// 8294A390), else to the first of its children that takes it (XuiElementInitUserFocus).
void SceneSetFocus(Element* scene) {
  const uint32_t user = FocusUserOf(scene);
  if (Element* last = ElementOf(scene->scene->focusChild); last != nullptr && IsDescendant(scene, last)) {
    SetUserFocus(last, user);
    return;
  }
  scene->scene->focusChild = 0;
  if (const NamedValue* path = FindValue(scene, u"DefaultFocus"); path != nullptr && !path->text.empty()) {
    Element* at = scene;
    std::u16string_view rest = path->text;
    while (at != nullptr && !rest.empty()) {
      const size_t split = rest.find_first_of(u"/.");
      const std::u16string_view id = rest.substr(0, split);
      rest = split == std::u16string_view::npos ? std::u16string_view() : rest.substr(split + 1);
      const auto child = std::find_if(at->children.begin(), at->children.end(), [&](const Element* each) { return each->id == id; });
      at = child != at->children.end() ? *child : nullptr;
    }
    if (at != nullptr) {
      SetUserFocus(at, user);
      return;
    }
  }
  std::vector<uiXuiHandle> children;
  for (const Element* child : scene->children) {
    children.push_back(child->Outer());
  }
  for (const uiXuiHandle child : children) {
    Element* at = ElementOf(child);
    if (at != nullptr && InitUserFocus(at, user) >= 0) {
      return;
    }
  }
}

// XuiSceneElement::ObjectProc's XN_SETFOCUS (826C1A84): the scene's own child that holds the control the focus went to
// (the control itself or one above it, sub_826B4768) becomes its current item; when that is another child than before,
// XN_SELCHANGED is bubbled from the scene (XuiContainerBubbleSelChanged 826D49F0). The guest passes the item numbers
// XuiControl keeps at +12 of its object, which the runtime does not keep; the scenes that read the change (the
// competition lobby's) look at the focus instead, so -1 goes for both.
void SceneNotifyFocus(Element* scene, const uiXuiNotify_s& notify) {
  if (notify.action != kXuiNotifySetFocus) {
    return;
  }
  Element* item = ElementOf(notify.source);
  while (item != nullptr && item->parent != scene) {
    item = item->parent;
  }
  if (item == nullptr || scene->scene->currentItem == item->Outer()) {
    return;
  }
  scene->scene->currentItem = item->Outer();
  BubbleSelChanged(scene, -1, -1);
}

void SceneRememberFocus(Element* focus) {
  for (Element* at = focus != nullptr ? focus->parent : nullptr; at != nullptr; at = at->parent) {
    if (at->scene != nullptr) {
      at->scene->focusChild = focus->Outer();
    }
  }
}

}  // namespace runtime

using namespace runtime;

// XuiSceneCreate(basePath, scenePath, initData, scene): the scene file's tree made from its package (the base path is
// the open package's memory:// url, uiXuiPackageData_s, and the scene path a file of it), its first scene taken out of
// the file's canvas, initialised with the init data. E_INVALIDARG without a path or out, kLoadFailed for a file the
// package lacks (logged once), kBadHandle for a file without a scene, the init's error when the scene refused it (the
// scene then destroyed).
int32_t uiXuiSceneCreate(const char16_t* basePath, const char16_t* scenePath, void* initData, uiXuiHandle* scene) {
  if (scenePath == nullptr || scene == nullptr) {
    return kXuiInvalidArg;
  }
  *scene = 0;
  Element* canvas = LoadSceneTree(basePath != nullptr ? std::u16string_view(basePath) : std::u16string_view(), scenePath);
  if (canvas == nullptr) {
    if (FirstMissing(scenePath)) {
      platform::LogWarn("ui: scene {} is not in its package ({}): not made", ToNarrow(scenePath), basePath != nullptr ? ToNarrow(basePath) : std::string());
    }
    return kLoadFailed;
  }
  Element* root = nullptr;
  const uiXuiClass_s* sceneClass = BuiltIn(BuiltInKind::kScene);
  for (Element* child : canvas->children) {
    if (ElementIsA(child, sceneClass)) {
      root = child;
      break;
    }
  }
  if (root != nullptr) {
    Unlink(root);
  }
  Destroy(canvas);
  if (root == nullptr) {
    return kBadHandle;
  }
  if (root->scene != nullptr) {
    root->scene->file = scenePath;
  }
  const int32_t result = SendInitialization(root, 0, initData);
  if (result < 0) {
    Destroy(root);
    return result;
  }
  *scene = root->Outer();
  return kXuiOk;
}

// XuiSceneNavigateFirst(parent, scene, user): the scene with no back scene, added under the parent (when it has no
// parent yet), told it was navigated to, given the user's focus (none for 254; the user of the focus under the parent
// for 253), its input held and its transition in played.
void uiXuiSceneNavigateFirst(uiXuiHandle parent, uiXuiHandle scene, uint32_t user) {
  const uint8_t userByte = static_cast<uint8_t>(user);
  if ((userByte >= 4 && userByte != kXuiAnyUser && userByte != kUserNone && userByte != kUserOfFocus) || scene == 0) {
    return;
  }
  Element* element = ElementOf(scene);
  if (element == nullptr) {
    return;
  }
  const Lock lock(element);
  uint32_t focusUser = userByte;
  if (userByte == kUserOfFocus) {
    const Element* top = ElementOf(parent);
    focusUser = top != nullptr ? FocusUserUnder(top) : kXuiAnyUser;
  }
  if (SetBackScene(element, 0) != 0) {
    return;
  }
  if (element->parent == nullptr) {
    if (parent == 0 || uiXuiElementAddChild(parent, element->Outer()) < 0) {
      return;
    }
  }
  Broadcast(element, kXmNavigated);
  if (focusUser != kUserNone) {
    InitUserFocus(element, focusUser);
  }
  element->inputDisabled = true;
  PlayTransition(element, kXuiTransitionTo, kActionPlay);
}

// XuiSceneNavigateForward(current, stayVisible, forward, user): the current scene asked where it goes (XM_NAV_FORWARD,
// which may change the scene); that scene gets the current one as its back scene, is put beside it (after it) when it
// has no parent, told it was navigated to and given the focus; the current one plays out (hidden at the end unless it
// stays visible) and the new one in. 1 when the current scene named no scene to go to.
int32_t uiXuiSceneNavigateForward(uiXuiHandle current, uint32_t stayVisible, uiXuiHandle forward, [[maybe_unused]] uint32_t user) {
  Element* from = ElementOf(current);
  Element* asked = ElementOf(forward);
  if (from == nullptr || asked == nullptr) {
    return kXuiInvalidArg;
  }
  const Lock lock(from);
  const uint32_t focusUser = FocusUserUnder(from);
  uiXuiMessage_s msg{};
  uint32_t data = 0;
  uiXuiMessageInit(&msg, kXmNavForward);
  uiXuiMessageExtra(&msg, &data, sizeof(data));
  data = asked->Outer();
  Send(from, &msg);
  Element* to = ElementOf(data);
  if (to == nullptr) {
    return 1;
  }
  const Lock lockTo(to);
  if (SetBackScene(to, from->Outer()) != 0) {
    return kXuiUnexpected;
  }
  uiXuiSceneInterruptTransitions(from->Outer());
  if (to->parent == nullptr) {
    Element* parent = from->parent;
    if (parent == nullptr) {
      return kNoParent;
    }
    auto self = std::find(parent->children.begin(), parent->children.end(), from);
    Element* next = self != parent->children.end() && self + 1 != parent->children.end() ? *(self + 1) : nullptr;
    AddChild(parent, to, next);
  }
  Broadcast(to, kXmNavigated);
  if (focusUser != kUserNone) {
    InitUserFocus(to, focusUser);
  }
  from->inputDisabled = true;
  to->inputDisabled = true;
  if (from->scene != nullptr) {
    from->scene->navigatingTo = to->Outer();
  }
  PlayTransition(from, kXuiTransitionFrom, stayVisible == 0 ? kActionHide : kActionPlay);
  PlayTransition(to, kXuiTransitionTo, kActionPlay);
  return kXuiOk;
}

// XuiSceneNavigateBack(current, back, user): back along the current scene's chain of back scenes to `back` (the scenes
// between destroyed); `back` put before the current scene when it has no parent, told it is returned to and given the
// focus; the current scene plays back out (and is destroyed) and `back` plays back in. E_UNEXPECTED when `back` is not
// in the chain.
int32_t uiXuiSceneNavigateBack(uiXuiHandle current, uiXuiHandle back, [[maybe_unused]] uint32_t user) {
  Element* from = ElementOf(current);
  Element* to = ElementOf(back);
  if (from == nullptr || to == nullptr) {
    return kXuiInvalidArg;
  }
  const Lock lock(from);
  const Lock lockTo(to);
  const uint32_t focusUser = FocusUserUnder(from);
  const uiXuiHandle target = to->Outer();
  const uiXuiHandle first = GetBackScene(from);
  if (first != target) {
    uiXuiHandle at = first;
    while (at != 0 && at != target) {
      Element* step = ElementOf(at);
      at = step != nullptr ? GetBackScene(step) : 0;
    }
    if (at != target) {
      return kXuiUnexpected;
    }
  }
  uiXuiSceneInterruptTransitions(from->Outer());
  if (first != target) {
    // The scenes between are let go, each forgetting its own back scene first.
    SetBackScene(from, target);
    uiXuiHandle between = first;
    while (between != 0 && between != target) {
      Element* step = ElementOf(between);
      if (step == nullptr) {
        break;
      }
      const uiXuiHandle next = GetBackScene(step);
      SetBackScene(step, 0);
      Destroy(step);
      between = next;
    }
  }
  if (to->parent == nullptr) {
    Element* parent = from->parent;
    if (parent == nullptr) {
      return kNoParent;
    }
    AddChild(parent, to, from);
  }
  uiXuiMessage_s msg{};
  uint32_t data = 0;
  uiXuiMessageInit(&msg, kXmNavReturn);
  uiXuiMessageExtra(&msg, &data, sizeof(data));
  data = from->Outer();
  Send(to, &msg);
  if (focusUser != kUserNone) {
    InitUserFocus(to, focusUser);
  }
  from->inputDisabled = true;
  to->inputDisabled = true;
  if (to->scene != nullptr) {
    to->scene->navigatingTo = from->Outer();
  }
  PlayTransition(from, kXuiTransitionBackFrom, kActionDestroy);
  if (to->scene != nullptr && ElementOf(target) != nullptr) {
    PlayTransition(to, kXuiTransitionBackTo, kActionPlay);
  }
  return kXuiOk;
}

int32_t uiXuiSceneSetBackScene(uiXuiHandle scene, uiXuiHandle back) {
  Element* element = AsScene(scene);
  if (element == nullptr) {
    return kBadHandle;
  }
  return SetBackScene(element, back) == 0 ? kXuiOk : kXuiUnexpected;
}

uiXuiHandle uiXuiSceneGetBackScene(uiXuiHandle scene) {
  Element* element = AsScene(scene);
  return element != nullptr ? GetBackScene(element) : 0;
}

// XuiScenePlayToTransition, PlayFromTransition and PlayBackFromTransition: the transition in (played only), out
// (played only) and back out (destroying the scene at its end).
int32_t uiXuiScenePlayToTransition(uiXuiHandle scene) {
  return PlayTransition(AsScene(scene), kXuiTransitionTo, kActionPlay);
}

int32_t uiXuiScenePlayFromTransition(uiXuiHandle scene) {
  return PlayTransition(AsScene(scene), kXuiTransitionFrom, kActionPlay);
}

int32_t uiXuiScenePlayBackFromTransition(uiXuiHandle scene) {
  return PlayTransition(AsScene(scene), kXuiTransitionBackFrom, kActionDestroy);
}

// XuiSceneInterruptTransitions(scene): a transition running on the scene it navigates to (or its back scene) and on
// the scene itself told to stop (XM_INTERRUPT), which ends it.
void uiXuiSceneInterruptTransitions(uiXuiHandle scene) {
  Element* element = AsScene(scene);
  if (element == nullptr) {
    return;
  }
  auto interrupt = [](Element* target) {
    if (target == nullptr || target->scene == nullptr || (target->scene->transitionFlags & 3) == 0) {
      return;
    }
    uiXuiMessage_s msg{};
    uiXuiMessageInit(&msg, kXmInterrupt);
    Send(target, &msg);
    SceneState* state = target->scene.get();
    if ((state->transitionFlags & 1) != 0) {
      CompleteTransition(target, state->transitionType, state->transitionAction);
    }
  };
  Element* other = AsScene(element->scene->navigatingTo != 0 ? element->scene->navigatingTo : GetBackScene(element));
  interrupt(other);
  interrupt(element);
}

void uiXuiSceneSetUnknown48(uiXuiHandle scene, uint32_t value) {
  if (Element* element = AsScene(scene)) {
    element->scene->fromIndex = value;
  }
}

void uiXuiSceneSetUnknown4C(uiXuiHandle scene, uint32_t value) {
  if (Element* element = AsScene(scene)) {
    element->scene->toIndex = value;
  }
}

// XuiPlayTransitionOnScene(scene, transition, type, action): the transition played on the scene's own timeline when
// the scene holds it; its visual is not kept (the runtime has no transition visuals), so otherwise it completes at once.
int32_t uiXuiPlayTransitionOnScene(uiXuiHandle scene, [[maybe_unused]] uint32_t transition, uint32_t type, uint32_t action) {
  return PlayTransition(AsScene(scene), type, action);
}

// XuiElementInitUserFocus(element, user): the user's focus to the element's outer object when it wants it, else to the
// first of its children that does (InitUserFocus); E_FAIL when none does, kXuiNoElement for no element.
int32_t uiXuiElementInitUserFocus(uiXuiHandle element, uint32_t user) {
  Element* at = ElementOf(uiXuiGetOuter(element));
  return at != nullptr ? InitUserFocus(at, user) : kXuiNoElement;
}

}  // namespace detip::native::ui

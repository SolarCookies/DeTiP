// ui_xui_class_pinata_hyperlist, native: XuiClassPinataHyperList_c, a list whose items each carry a hyper list unit
// (uiXuiHyperListUnit_s): up to four links to game objects the player can step through and follow.

#include <algorithm>
#include <cstring>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kXmSetSourceText = 2016;
constexpr float kUnitScale = 1.0f;

// The scene states the tick runs in: idle (0) always, a transition (1 and 2) only when the list asks for it.
constexpr int32_t kSceneStateTransitionEnd = 3;

// The keys that step between an item's links: the dpad and the left thumb's left go back, their right goes on.
constexpr uint32_t kKeyDpadLeft = 22546;
constexpr uint32_t kKeyLinkKeys = 18;  // from the dpad left to the left thumb left
constexpr uint32_t kKeyDpadLeftCode = 0;
constexpr uint32_t kKeyDpadRightCode = 1;
constexpr uint32_t kKeyThumbRightCode = 16;
constexpr uint32_t kKeyThumbLeftCode = 17;

constexpr uint32_t kUsers = 4;
constexpr uint32_t kSceneWorkspaceUi = 1;

uiXuiHyperList_s* Hyper(void* self) {
  return static_cast<uiXuiHyperList_s*>(self);
}

const uiXuiHyperListFuncs_s* HyperFuncs(const uiXuiHyperList_s* self) {
  return reinterpret_cast<const uiXuiHyperListFuncs_s*>(self->list.vtable.get());
}

// Item `index` of the list (no range check, as inlined).
uiXuiListItem_s* Item(const uiXuiHyperList_s* self, uint32_t index) {
  const ds::dsList_s* items = self->list.items;
  return reinterpret_cast<uiXuiListItem_s*>(items->base + items->blockSize * index);
}

// The inlined copy of a 6 byte game id: nothing when the two are one.
void CopyGameId(obj::gameIdComplete_s* dst, const obj::gameIdComplete_s* src) {
  if (dst == src) {
    return;
  }
  std::memcpy(dst, src, sizeof(obj::gameIdComplete_s));
}

// The units the items' words name (native only): a list item's word at +40 is an id, one more than the unit's index
// here, as a word cannot hold a pointer in 64 bit.
std::vector<uiXuiHyperListUnit_s*>& Units() {
  static std::vector<uiXuiHyperListUnit_s*> units;
  return units;
}

// The element with focus, as the game inlines XuiGetFocus: the any user's, else the first user's that has one, else 0.
uiXuiHandle FocusedElement() {
  const uiXuiHandle any = uiXuiGetFocus(kXuiAnyUser);
  if (any != 0) {
    return any;
  }
  for (uint32_t user = 0; user < kUsers; ++user) {
    const uiXuiHandle focus = uiXuiGetFocus(user);
    if (focus != 0) {
      return focus;
    }
  }
  return 0;
}

// The handle as the XUI element class, 0 when the class is not known yet, the handle is no element or has no object
// (the original casts it and reads the object out of it).
uiXuiHandle ElementObject(uiXuiHandle handle) {
  uiXuiClass_s* elementClass = uiXuiElementClass();
  if (elementClass == nullptr) {
    return 0;
  }
  const uiXuiHandle element = uiXuiDynamicCast(handle, elementClass);
  if (element == 0) {
    return 0;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(element, &object) < 0 || object == nullptr) {
    return 0;
  }
  return element;
}

}  // namespace

uiXuiHyperListUnit_s* uiXuiListItemGetHyperUnit(const uiXuiListItem_s* item) {
  const uint32_t id = item->unknown_28;
  std::vector<uiXuiHyperListUnit_s*>& units = Units();
  if (id == 0 || id > units.size()) {
    return nullptr;
  }
  return units[id - 1];
}

void uiXuiListItemSetHyperUnit(uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit) {
  std::vector<uiXuiHyperListUnit_s*>& units = Units();
  uint32_t id = item->unknown_28;
  if (id != 0 && id <= units.size()) {
    units[id - 1] = nullptr;
  }
  if (unit == nullptr) {
    item->unknown_28 = 0;
    return;
  }
  id = 0;
  for (size_t index = 0; index < units.size(); ++index) {
    if (units[index] == nullptr) {
      id = static_cast<uint32_t>(index + 1);
      break;
    }
  }
  if (id == 0) {
    units.push_back(nullptr);
    id = static_cast<uint32_t>(units.size());
  }
  units[id - 1] = unit;
  item->unknown_28 = id;
}

// XuiMessage(msg), the copy with XM_SET_SOURCE_TEXT folded in: the message cleared, its size and id set. Returns msg.
uiXuiMessage_s* XuiMessageSourceText(uiXuiMessage_s* msg) {
  *msg = uiXuiMessage_s{};
  msg->size = sizeof(uiXuiMessage_s);
  msg->id = kXmSetSourceText;
  return msg;
}
DETIP_NATIVE(sub_825BE6B0, XuiMessageSourceText);

// XuiMessageExtra(msg, data), the copy with the 40 bytes of the source text's data folded in: the data cleared and
// attached to the message.
void XuiMessageExtra40(uiXuiMessage_s* msg, uiXuiSetSourceText_s* data) {
  msg->data = data;
  std::memset(data, 0, sizeof(uiXuiSetSourceText_s));
  msg->dataSize = sizeof(uiXuiSetSourceText_s);
}
DETIP_NATIVE(sub_825BE6E0, XuiMessageExtra40);

// XuiClassPinataHyperList_c::XuiClassPinataHyperList_c(this): a list with no selection callback and the list's own
// visual empty. Returns this.
uiXuiHyperList_s* XuiClassPinataHyperList_c__XuiClassPinataHyperList_c(uiXuiHyperList_s* self) {
  XuiClassList_c__XuiClassList_c(&self->list);
  self->selectionChanged = nullptr;
  self->list.vtable = &XuiClassPinataHyperList_cGetFuncs()->list;
  self->entryName[0] = 0;
  self->tickWhileTransitioning = 0;
  return self;
}
DETIP_NATIVE(sub_825BE728, XuiClassPinataHyperList_c__XuiClassPinataHyperList_c);

// XuiClassPinataHyperList_c::InitListItem(this, index, item): a new cleared unit (scale 1) the list fills for the item;
// kept on the item and marked dirty when filled, freed otherwise. Whether it was filled.
int32_t XuiClassPinataHyperList_c__InitListItem(void* instance, uint32_t index, uiXuiListItem_s* item) {
  uiXuiHyperList_s* self = Hyper(instance);
  uiXuiHyperListUnit_s* unit = static_cast<uiXuiHyperListUnit_s*>(gl::glMemAlloc(sizeof(uiXuiHyperListUnit_s)));
  std::memset(unit, 0, sizeof(uiXuiHyperListUnit_s));
  unit->scale = kUnitScale;
  const uint32_t filled = HyperFuncs(self)->initHyperListUnit(self, unit, item, index);
  if (filled == 0) {
    gl::glMemFree(unit);
    return 0;
  }
  uiXuiListItemSetHyperUnit(item, unit);
  unit->dirty = 1;
  return static_cast<int32_t>(filled);
}
DETIP_NATIVE(sub_825BE778, XuiClassPinataHyperList_c__InitListItem);

// XuiClassPinataHyperList_c::KillListItem(this, index, item): the list told the item's unit goes, the unit freed.
int32_t XuiClassPinataHyperList_c__KillListItem(void* instance, uint32_t index, uiXuiListItem_s* item) {
  uiXuiHyperList_s* self = Hyper(instance);
  uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
  HyperFuncs(self)->killHyperListUnit(self, unit, item, index);
  gl::glMemFree(unit);
  uiXuiListItemSetHyperUnit(item, nullptr);
  return 0;
}
DETIP_NATIVE(sub_825BE818, XuiClassPinataHyperList_c__KillListItem);

// XuiClassPinataHyperList_c::OnTick(this): while the scene allows it (idle, or in a transition with
// tickWhileTransitioning set) and the list has focus, every shown item whose unit became the selection and is drawn
// hands the selection change on.
void XuiClassPinataHyperList_c__OnTick(void* instance) {
  uiXuiHyperList_s* self = Hyper(instance);
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(self->list.handle, &parent);
  uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(parent);
  const uint32_t state = static_cast<uint32_t>(scene->state);
  if (state >= 1) {
    if (state >= static_cast<uint32_t>(kSceneStateTransitionEnd) || self->tickWhileTransitioning == 0) {
      return;
    }
  }
  if (uiXuiElementTreeHasFocus(self->list.handle) == 0) {
    return;
  }
  const int32_t count = self->list.vtable->getItemCount(self);
  for (int32_t index = 0; index < count; ++index) {
    const uiXuiHandle control = CXuiList__GetItemControl(self->list.handle, index);
    if (control == 0) {
      continue;
    }
    uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(Item(self, static_cast<uint32_t>(index)));
    if (unit->selectionChanged == 0 || unit->dirty != 0) {
      continue;
    }
    if (uiXuiElementIsShown(control) == 0) {
      continue;
    }
    XuiClassPinataHyperList_c__MeHandleSelectionChanged(self);
    unit->selectionChanged = 0;
    unit->selectionShown = 1;
  }
}
DETIP_NATIVE(sub_825BE868, XuiClassPinataHyperList_c__OnTick);

// XuiClassPinataHyperList_c::OnSetFocus(this, other): the current selection handed to the list's selection step.
int32_t XuiClassPinataHyperList_c__OnSetFocus(void* instance, uint32_t other) {
  uiXuiHyperList_s* self = Hyper(instance);
  const int32_t selection = XuiContainerGetCurSel(self->list.handle);
  return self->list.vtable->onSetCurrentSelection(self, static_cast<uint32_t>(selection));
}
DETIP_NATIVE(sub_825BEB68, XuiClassPinataHyperList_c__OnSetFocus);

// XuiClassPinataHyperList_c::OnItemNavigate(this, item, index, oldItem, old): the UI's short down sound, and the item's
// unit back to its first link.
void XuiClassPinataHyperList_c__OnItemNavigate(void* instance, uiXuiListItem_s* item, int32_t index, uiXuiListItem_s* oldItem, int32_t old) {
  uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
  uiSystemPinataPlayShortDownSfx(uiXuiSystemGetSceneWorkspace(uiSystemInstGetXuiSystem(), kSceneWorkspaceUi));
  unit->selected = 0;
}
DETIP_NATIVE(sub_825BEBB8, XuiClassPinataHyperList_c__OnItemNavigate);

// XuiClassPinataHyperList_c::OnSetCurrentSelection(this, selection): every unit marked dirty, only the selection's as
// the new selection. Returns 1, so the list does not take the selection as handled.
int32_t XuiClassPinataHyperList_c__OnSetCurrentSelection(void* instance, uint32_t selection) {
  uiXuiHyperList_s* self = Hyper(instance);
  const int32_t count = static_cast<int32_t>(self->list.items->listSize);
  for (int32_t index = 0; index < count; ++index) {
    uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(Item(self, static_cast<uint32_t>(index)));
    unit->selectionChanged = static_cast<uint32_t>(index) == selection ? 1u : 0u;
    unit->selectionShown = 0;
    unit->dirty = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_825BEC00, XuiClassPinataHyperList_c__OnSetCurrentSelection);

// uiXuiHyperListUnitSetLinkData(unit, link, kind, data, gameId, shown): a link of the unit set (the game id copied, or
// an empty id, 0 with key 0xFF, without one); the link count grows to cover it.
void uiXuiHyperListUnitSetLinkData(uiXuiHyperListUnit_s* unit, uint32_t link, int32_t kind, int32_t data, const obj::gameIdComplete_s* gameId, uint32_t shown) {
  uiXuiHyperListLink_s* entry = &unit->links[link];
  entry->kind = kind;
  entry->data = data;
  entry->shown = shown;
  if (gameId != nullptr) {
    CopyGameId(&entry->gameId, gameId);
  } else {
    entry->gameId.id = 0;
    entry->gameId.key = 0xFF;
    entry->gameId.unknown_03 = 0;
    entry->gameId.save = 0;
  }
  unit->linkCount = std::max(unit->linkCount, link + 1);
}
DETIP_NATIVE(sub_825BEFB0, uiXuiHyperListUnitSetLinkData);

// uiXuiHyperListUnitGetSelectedLinkData(unit, data, gameId): the current link's data and game id (each when asked
// for). Its kind.
uint32_t uiXuiHyperListUnitGetSelectedLinkData(uiXuiHyperListUnit_s* unit, int32_t* data, obj::gameIdComplete_s* gameId) {
  const uiXuiHyperListLink_s* link = &unit->links[unit->selected];
  if (data != nullptr) {
    *data = link->data;
  }
  if (gameId != nullptr) {
    CopyGameId(gameId, &link->gameId);
  }
  return static_cast<uint32_t>(link->kind);
}
DETIP_NATIVE(sub_825BF088, uiXuiHyperListUnitGetSelectedLinkData);

// uiXuiHyperListUnitSetVisual(unit, name): the unit's visual name set, or cleared for none; the unit marked dirty.
void uiXuiHyperListUnitSetVisual(uiXuiHyperListUnit_s* unit, const char16_t* name) {
  if (name != nullptr && name[0] != 0) {
    libcmt::wcsncpy_s(unit->visual, kHyperListVisualChars, name, kHyperListVisualChars - 1);
    unit->dirty = 1;
    return;
  }
  unit->visual[0] = 0;
  unit->dirty = 1;
}
DETIP_NATIVE(sub_825BF158, uiXuiHyperListUnitSetVisual);

// XuiClassPinataHyperList_c::OnRender(this): every item with a control brought up to date: a dirty unit's visual set as
// the control's Visual property when it changed, its link_Top marker shown as the unit says (hidden on the first item
// drawn), and the unit's scale given to the control's element. The property string read is let go at the end.
void XuiClassPinataHyperList_c__OnRender(void* instance) {
  uiXuiHyperList_s* self = Hyper(instance);
  uint32_t propertyId = 0;
  uiXuiPropValue_s value{};
  const int32_t count = self->list.vtable->getItemCount(self);
  bool first = true;
  for (int32_t index = 0; index < count; ++index) {
    const uiXuiHandle control = CXuiList__GetItemControl(self->list.handle, index);
    if (control == 0) {
      continue;
    }
    uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(Item(self, static_cast<uint32_t>(index)));
    if (unit->dirty != 0) {
      const char16_t* name = unit->visual[0] != 0 ? unit->visual : self->entryName;
      uiXuiObjectGetPropertyId(control, u"Visual", &propertyId);
      const uint32_t id = propertyId;
      uiXuiObjectGetProperty(control, id, 0, &value);
      if (libcmt::wcscoll(name, value.text) != 0) {
        uiXuiPropValueFromString(name, kXuiPropTypeString, &value);
        uiXuiObjectSetProperty(control, id, 0, &value);
      }
    }
    if (first || unit->dirty != 0) {
      uiXuiHandle marker = 0;
      uiXuiHandle visual = 0;
      uiXuiControlGetVisual(control, &visual);
      if (uiXuiElementGetChildById(visual, u"link_Top", &marker) >= 0) {
        if (first) {
          if (uiXuiElementIsShown(marker) != 0) {
            uiXuiElementSetShow(marker, 0);
          }
        } else {
          const int32_t shown = uiXuiElementIsShown(marker);
          const uint32_t wanted = unit->markerShown;
          if (static_cast<int32_t>(wanted) != shown) {
            uiXuiElementSetShow(marker, wanted);
          }
        }
      }
    }
    const float scale = unit->scale;
    const uiXuiHandle element = ElementObject(control);
    if (element != 0) {
      uiXuiElementSetDrawScale(element, scale);
    }
    first = false;
    unit->dirty = 0;
  }
  if (value.type == kXuiPropTypeString && value.text != nullptr) {
    uiXuiPropValueClear(&value);
  }
}
DETIP_NATIVE(sub_825BE968, XuiClassPinataHyperList_c__OnRender);

// XuiClassPinataHyperList_c::OnKeyDown(this, key, user): unless the list is locked, a left or right on the dpad or the
// left thumb while the focus is in the list steps the selected item's current link back or on, and the change is
// handed on. Returns 1 when the key was used or the list is locked, else 0.
uint32_t XuiClassPinataHyperList_c__OnKeyDown(void* instance, uint32_t key, uint32_t user) {
  uiXuiHyperList_s* self = Hyper(instance);
  if (self->list.locked != 0) {
    return 1;
  }
  uiXuiHandle parent = 0;
  if (uiXuiElementGetParent(FocusedElement(), &parent) < 0 || parent != self->list.handle) {
    return 0;
  }
  const uint32_t code = key - kKeyDpadLeft;
  if (code >= kKeyLinkKeys) {
    return 0;
  }
  const bool back = code == kKeyDpadLeftCode || code == kKeyThumbLeftCode;
  const bool on = code == kKeyDpadRightCode || code == kKeyThumbRightCode;
  if (!back && !on) {
    return 0;
  }
  uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&self->list);
  if (item == nullptr) {
    return 0;
  }
  uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
  if (back) {
    const uint32_t current = unit->selected;
    if (current == 0) {
      return 0;
    }
    unit->selected = current - 1;
  } else {
    const uint32_t links = unit->linkCount;
    if (links == 0) {
      return 0;
    }
    const uint32_t current = unit->selected;
    if (!(current < links - 1)) {
      return 0;
    }
    unit->selected = current + 1;
  }
  XuiClassPinataHyperList_c__MeHandleSelectionChanged(self);
  return 1;
}
DETIP_NATIVE(sub_825BEC60, XuiClassPinataHyperList_c__OnKeyDown);

// XuiClassPinataHyperList_c::MeHandleSelectionChanged(this): with a selection callback, outside an insert and with an
// item selected, the callback told about the item's current link: the link's element (hyperlink_N of the selected
// control's visual when the unit has links, else the control), its size, its position on screen and its angle (the
// rotation's z, negated unless w is positive).
void XuiClassPinataHyperList_c__MeHandleSelectionChanged(uiXuiHyperList_s* self) {
  const uiXuiHyperListSelectionFunc callback = self->selectionChanged;
  if (callback == nullptr || self->list.inserting != 0) {
    return;
  }
  uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&self->list);
  if (item == nullptr) {
    return;
  }
  uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(self->list.handle, &parent);
  uiXuiHandle element = 0;
  XuiContainerGetCurSelItem(self->list.handle, &element);
  XuiClass_Scene___MeEnsureXuiClass_Scene();
  void* object = nullptr;
  uiXuiObjectFromHandle(element, &object);
  if (unit->linkCount > 0) {
    uiXuiHandle visual = 0;
    uiXuiControlGetVisual(element, &visual);
    char16_t* name = uiTextBuffer();
    name[0] = 0;
    gl::glStringUnicodePrintf(name, kUiTextBufferSize, u"hyperlink_%u", unit->selected);
    // Stage 1 reads the child from its frame even when the lookup fails (whatever the frame held); natively none.
    uiXuiHandle child = 0;
    uiXuiElementGetChildById(visual, name, &child);
    element = child;
  }
  float width = 0.0f;
  float height = 0.0f;
  ml::mlQuat rotation{};
  ml::mlMtx44 transform{};
  uiXuiElementGetBounds(element, &width, &height);
  uiXuiElementGetRotation(element, &rotation);
  if (element != 0) {
    const uiXuiHandle elementObject = ElementObject(element);
    if (elementObject != 0) {
      uiXuiElementGetFullXForm(elementObject, &transform);
    }
  }
  ml::mlVec2 position{transform.m[3][0], transform.m[3][1]};
  const float angle = rotation.w > 0.0f ? rotation.z : -rotation.z;
  callback(self->list.handle, item, unit, &position, width, height, angle);
}
DETIP_NATIVE(sub_825BEE20, XuiClassPinataHyperList_c__MeHandleSelectionChanged);

namespace {

void NullList(void*) {}
int32_t ZeroAnswer(void*) {
  return 0;
}
uint32_t ZeroKey(void*, uint32_t, uint32_t) {
  return 0;
}
int32_t ZeroWord(void*, uint32_t) {
  return 0;
}
uint32_t ZeroInitUnit(void*, uiXuiHyperListUnit_s*, uiXuiListItem_s*, uint32_t) {
  return 0;
}
void NullKillUnit(void*, uiXuiHyperListUnit_s*, uiXuiListItem_s*, uint32_t) {}

}  // namespace

// vtbl_XuiClassPinataHyperList_c (0x8214B3F0): XuiClassList_c's with the hyper list's message map, tick, item, render,
// key and focus slots; the unit's fill answers 0 (rex_Null) and its kill does nothing.
const uiXuiHyperListFuncs_s* XuiClassPinataHyperList_cGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    funcs->list = *XuiClassList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = XuiClassPinataHyperList_c__DispatchMessageMap;
    funcs->list.onTick = XuiClassPinataHyperList_c__OnTick;
    funcs->list.initListItem = XuiClassPinataHyperList_c__InitListItem;
    funcs->list.killListItem = XuiClassPinataHyperList_c__KillListItem;
    funcs->list.getItemCount = ZeroAnswer;
    funcs->list.onCheckChanged = ZeroWord;
    funcs->list.onItemNavigate = XuiClassPinataHyperList_c__OnItemNavigate;
    funcs->list.onSetCurrentSelection = XuiClassPinataHyperList_c__OnSetCurrentSelection;
    funcs->list.onRender = XuiClassPinataHyperList_c__OnRender;
    funcs->list.onKeyDown = XuiClassPinataHyperList_c__OnKeyDown;
    funcs->list.onKeyUp = ZeroKey;
    funcs->list.onSetFocus = XuiClassPinataHyperList_c__OnSetFocus;
    funcs->list.onKillFocus = ZeroWord;
    funcs->list.onInit = NullList;
    funcs->list.onDestroy = NullList;
    funcs->initHyperListUnit = ZeroInitUnit;
    funcs->killHyperListUnit = NullKillUnit;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui

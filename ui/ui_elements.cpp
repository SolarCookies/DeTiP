// ui, elements: the tree (children, parents, ids), an element's transform, size, opacity and show state, the
// users' focus, controls and their visuals, texts and images, lists and containers, and the video element. Each call
// answers as XUI's did, missing elements included: a lookup of an id no child has gives kNotFound and a null handle, a
// control without a visual has none, a setter on a handle that is not an element of its class fails with kBadHandle.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/render/render_movie.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "platform/platform_win32.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui {

namespace runtime {

namespace {

// The element of every user's focus (XUI's focus slots, one a user, and the any user one at 0x83E9E1C8).
constexpr uint32_t kUsers = 4;
uiXuiHandle g_focus[kUsers + 1] = {};

uint32_t FocusSlot(uint32_t user) {
  return std::min(kUsers, user);
}

// XM_KILL_FOCUS or XM_SET_FOCUS to an element, the other element of the change in the data.
void SendFocusMessage(Element* element, uint32_t id, uiXuiHandle other) {
  uiXuiMessage_s msg{};
  uint32_t data[2] = {};
  uiXuiMessageInit(&msg, id);
  uiXuiMessageExtra(&msg, data, sizeof(data));
  data[0] = other;
  Send(element, &msg);
}

}  // namespace

void ForgetFocus(const Element* element) {
  for (uiXuiHandle& focus : g_focus) {
    if (focus == element->Outer()) {
      focus = 0;
    }
  }
}

Element* UserFocus(uint32_t user) {
  return ElementOf(g_focus[FocusSlot(user)]);
}

// XuiElementGetFocusUser (826B2D58): the user whose focus is on the element, kXuiAnyUser when none is (or only the any
// user slot holds it).
uint32_t FocusUserOf(const Element* element) {
  for (uint32_t user = 0; user < kUsers; ++user) {
    if (element != nullptr && g_focus[user] == element->Outer()) {
      return user;
    }
  }
  return kXuiAnyUser;
}

bool IsDescendant(const Element* ancestor, const Element* element) {
  for (const Element* at = element != nullptr ? element->parent : nullptr; at != nullptr; at = at->parent) {
    if (at == ancestor) {
      return true;
    }
  }
  return false;
}

// XuiElementTreeGetFocus (826B2CB8): the first user's focus (the any user slot last) that is the element or under it.
Element* TreeFocus(const Element* element) {
  for (uint32_t user = 0; user <= kUsers; ++user) {
    Element* focus = UserFocus(user);
    if (focus != nullptr && (focus == element || IsDescendant(element, focus))) {
      return focus;
    }
  }
  return nullptr;
}

// The focus of a user moved to an element: the old one told it lost it, the new one told it has it.
void SetUserFocus(Element* element, uint32_t user) {
  uiXuiHandle& slot = g_focus[FocusSlot(user)];
  const uiXuiHandle old = slot;
  const uiXuiHandle next = element != nullptr ? element->Outer() : 0;
  if (old == next) {
    return;
  }
  slot = next;
  if (Element* lost = ElementOf(old)) {
    SendFocusMessage(lost, kXmKillFocus, next);
  }
  if (element != nullptr) {
    SceneRememberFocus(element);
    SendFocusMessage(element, kXmSetFocus, old);
  }
}

// XUI's Anchor bits: the sides of its parent an element keeps its distance to (both sides of an axis stretch it), or
// the parent's middle.
void LayoutAnchored(Element* element, float oldWidth, float oldHeight) {
  constexpr uint32_t kLeft = 1, kTop = 2, kRight = 4, kBottom = 8, kMiddleX = 16, kMiddleY = 32;
  const float dw = element->width - oldWidth;
  const float dh = element->height - oldHeight;
  if (dw == 0.0f && dh == 0.0f) {
    return;
  }
  for (Element* child : element->children) {
    const NamedValue* prop = FindValue(child, u"Anchor");
    const uint32_t anchor = prop != nullptr ? prop->value.value : 0;
    const float width = child->width;
    const float height = child->height;
    if ((anchor & kLeft) != 0 && (anchor & kRight) != 0) {
      child->width += dw;
    } else if ((anchor & kRight) != 0) {
      child->position.x += dw;
    } else if ((anchor & kMiddleX) != 0) {
      child->position.x += dw * 0.5f;
    }
    if ((anchor & kTop) != 0 && (anchor & kBottom) != 0) {
      child->height += dh;
    } else if ((anchor & kBottom) != 0) {
      child->position.y += dh;
    } else if ((anchor & kMiddleY) != 0) {
      child->position.y += dh * 0.5f;
    }
    LayoutAnchored(child, width, height);
  }
}

void AttachVisual(Element* control) {
  const uiXuiPackageNode_s* visual = control->visualName.empty() ? nullptr : FindVisual(control->visualName);
  Element* made = visual != nullptr ? MakeTree(*visual, "skin") : nullptr;
  if (made == nullptr) {
    return;
  }
  AddChild(control, made, control->children.empty() ? nullptr : control->children.front());
  const float width = made->width;
  const float height = made->height;
  made->width = control->width;
  made->height = control->height;
  LayoutAnchored(made, width, height);
  PlayControlVisual(control, ControlVisualCause::kRefresh);
}

// XuiControl's Visual property set: a control asked for another visual lets its old one go (its first child, when that
// is an XuiVisual) and takes the skin's visual of the new name; the same name changes nothing.
void SetVisual(Element* control, std::u16string_view name) {
  if (control->visualName == name) {
    return;
  }
  control->visualName = std::u16string(name);
  if (!control->children.empty() && ElementIsA(control->children.front(), BuiltIn(BuiltInKind::kVisual))) {
    Destroy(control->children.front());
  }
  AttachVisual(control);
  if (ElementIsA(control, BuiltIn(BuiltInKind::kList))) {
    ListVisualChanged(control);
  }
}

namespace {

// XUI's visual states (0x820CAD24): the named range a state plays, and the state played instead when a control's visual
// lacks the range (-1: none). Controls use the first five; the others are buttons', check boxes', list items' and
// scroll ends'.
struct VisualState {
  const char16_t* start;
  const char16_t* end;
  int32_t fallback;
};

constexpr VisualState kVisualStates[] = {
    {u"Normal", u"EndNormal", -1},
    {u"Focus", u"EndFocus", 0},
    {u"KillFocus", u"EndNormal", 0},
    {u"NormalDisable", u"EndNormalDisable", 0},
    {u"FocusDisable", u"EndFocusDisable", 1},
    {u"Press", u"EndPress", 1},
    {u"NormalPress", u"EndNormalPress", 5},
    {u"NormalCheck", u"EndNormalCheck", 0},
    {u"FocusCheck", u"EndFocusCheck", 7},
    {u"NormalCheckDisable", u"EndNormalCheckDisable", 7},
    {u"FocusCheckDisable", u"EndFocusCheckDisable", 8},
    {u"NormalSel", u"EndNormalSel", 0},
    {u"NormalSelCheck", u"EndNormalSelCheck", 11},
    {u"NormalSelDisable", u"EndNormalSelDisable", 11},
    {u"NormalSelCheckDisable", u"EndNormalSelCheckDisable", 13},
    {u"ScrollMore", u"EndScrollMore", 0},
    {u"Scrolling", u"EndScrolling", 15},
    {u"ScrollMoreDisable", u"EndScrollMoreDisable", 15},
    {u"InitFocus", u"EndInitFocus", 1},
    {u"InitFocusDisable", u"EndInitFocusDisable", 4},
    {u"InitFocusCheck", u"EndInitFocusCheck", 8},
    {u"InitFocusCheckDisable", u"EndInitFocusCheckDisable", 10},
    {u"PressDisable", u"EndPressDisable", 6},
    {u"KillFocus", u"EndKillFocus", 2},
};

constexpr uint32_t kStateNormal = 0, kStateFocus = 1, kStateKillFocus = 23, kStateNormalDisable = 3, kStateFocusDisable = 4;
constexpr uint32_t kStateNormalCheck = 7, kStateFocusCheck = 8, kStateNormalCheckDisable = 9, kStateFocusCheckDisable = 10;

// XuiControlPlayOptionalVisual (826B31A0, Xui::_XuiControlPlayOptionalVisual 826B3128): the state's range played on the
// control's visual, or the first state of its fallbacks the visual has. False when it has none of them.
bool PlayOptionalVisual(uiXuiHandle control, uint32_t state) {
  for (int32_t at = static_cast<int32_t>(state); at >= 0; at = kVisualStates[at].fallback) {
    if (uiXuiControlPlayVisualRangeEx(control, kVisualStates[at].start, nullptr, kVisualStates[at].end, 1) >= 0) {
      return true;
    }
  }
  return false;
}

}  // namespace

bool PlayVisualState(Element* control, ControlVisualState state) {
  return control != nullptr && PlayOptionalVisual(control->Outer(), static_cast<uint32_t>(state));
}

// XuiControlElement::PlayVisual (826C1638): the visual of a control shows its state: Focus while it or anything under it
// has a user's focus, Normal (KillFocus as it loses the focus) while not, each Disable while the control is disabled.
// XUI plays it as the visual is attached, as the enable state is set (XM_SET_ENABLESTATE) and as the focus comes or
// goes (XM_SET_FOCUS and XM_KILL_FOCUS). Its InitFocus ranges, for a focus given while a scene navigates, are not told
// apart yet. A slider then holds its body at its value's frame again (Xui::XuiSliderElement::ObjectProc's
// XM_PLAY_VISUAL, 826CD6B8), as the range just played runs through the body's timeline too.
void PlayControlVisual(Element* control, ControlVisualCause cause) {
  if (control == nullptr || control->children.empty() || !ElementIsA(control->children.front(), BuiltIn(BuiltInKind::kVisual))) {
    return;
  }
  if (ElementIsA(control, BuiltIn(BuiltInKind::kListItem)) && ListItemPlayVisual(control, cause)) {
    return;
  }
  const uiXuiHandle handle = control->Outer();
  const bool focused = cause == ControlVisualCause::kRefresh ? uiXuiElementTreeHasFocus(handle) != 0 : cause == ControlVisualCause::kFocusGained;
  // A checked check box or list item (Xui::XuiCheckboxCommon::PlayVisual, 826C2B80) plays the Check ranges, whatever
  // the focus change; its InitFocusCheck ranges are not told apart, as InitFocus is not.
  if (control->checked && ElementIsA(control, BuiltIn(BuiltInKind::kCheckbox))) {
    if (focused) {
      PlayOptionalVisual(handle, control->enabled ? kStateFocusCheck : kStateFocusCheckDisable);
    } else {
      PlayOptionalVisual(handle, control->enabled ? kStateNormalCheck : kStateNormalCheckDisable);
    }
    return;
  }
  uint32_t state = kStateNormal;
  if (focused) {
    state = control->enabled ? kStateFocus : kStateFocusDisable;
  } else if (!control->enabled) {
    state = kStateNormalDisable;
  } else if (cause == ControlVisualCause::kFocusLost) {
    state = kStateKillFocus;
  }
  PlayOptionalVisual(handle, state);
  if (ElementIsA(control, BuiltIn(BuiltInKind::kSlider))) {
    SliderShowProgress(control, focused, true);
  }
}

ml::mlMtx44 MultiplyMatrices(const ml::mlMtx44& a, const ml::mlMtx44& b) {
  ml::mlMtx44 out;
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      out.m[row][column] = a.m[row][0] * b.m[0][column] + a.m[row][1] * b.m[1][column] + a.m[row][2] * b.m[2][column] + a.m[row][3] * b.m[3][column];
    }
  }
  return out;
}

// Row vectors: v * (pivot back) * scale * rotation * (pivot) * translation, multiplied out.
ml::mlMtx44 LocalTransform(const Element* element) {
  const ml::mlQuat& q = element->rotation;
  const ml::mlVec& scale = element->scale;
  const ml::mlVec& pivot = element->pivot;
  const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z, wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
  const float x[3] = {scale.x * (1.0f - 2.0f * (yy + zz)), scale.x * (2.0f * (xy + wz)), scale.x * (2.0f * (xz - wy))};
  const float y[3] = {scale.y * (2.0f * (xy - wz)), scale.y * (1.0f - 2.0f * (xx + zz)), scale.y * (2.0f * (yz + wx))};
  const float z[3] = {scale.z * (2.0f * (xz + wy)), scale.z * (2.0f * (yz - wx)), scale.z * (1.0f - 2.0f * (xx + yy))};
  const float place[3] = {pivot.x + element->position.x, pivot.y + element->position.y, pivot.z + element->position.z};
  ml::mlMtx44 local;
  for (int column = 0; column < 3; ++column) {
    local.m[0][column] = x[column];
    local.m[1][column] = y[column];
    local.m[2][column] = z[column];
    local.m[3][column] = place[column] - (pivot.x * x[column] + pivot.y * y[column] + pivot.z * z[column]);
  }
  local.m[0][3] = local.m[1][3] = local.m[2][3] = 0.0f;
  local.m[3][3] = 1.0f;
  return local;
}

}  // namespace runtime

using namespace runtime;

namespace {

// The element of a handle when it is one of the class (XUI's casts in front of every element call), else null.
Element* As(uiXuiHandle handle, BuiltInKind kind) {
  Element* element = ElementOf(handle);
  return ElementIsA(element, BuiltIn(kind)) ? element : nullptr;
}

Element* AsElement(uiXuiHandle handle) {
  return As(handle, BuiltInKind::kElement);
}

Element* AsControl(uiXuiHandle handle) {
  return As(handle, BuiltInKind::kControl);
}

// The visual of a control: its first child when that is an XuiVisual (XuiControlGetVisual, 826B2F20).
Element* VisualOf(Element* control) {
  if (control == nullptr || control->children.empty()) {
    return nullptr;
  }
  Element* first = control->children.front();
  return ElementIsA(first, BuiltIn(BuiltInKind::kVisual)) ? first : nullptr;
}

// A string kept by an element, handed out as XUI handed out its text.
int32_t SetText(Element* element, const char16_t* text) {
  if (element == nullptr) {
    return kBadHandle;
  }
  element->text = text != nullptr ? std::u16string(text) : std::u16string();
  return kXuiOk;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The tree
// ---------------------------------------------------------------------------------------------------------------------

// XuiElementGetChildById(element, id, child): the direct child of that id (CXuiElement::GetChildById, 826B4608).
// E_INVALIDARG without an id or out, kXuiNoElement for a handle that is not an element, kNotFound when no child has it;
// the child is cleared first.
int32_t uiXuiElementGetChildById(uiXuiHandle element, const char16_t* id, uiXuiHandle* child) {
  if (id == nullptr || child == nullptr) {
    return kXuiInvalidArg;
  }
  *child = 0;
  Element* parent = AsElement(element);
  if (parent == nullptr) {
    return kXuiNoElement;
  }
  for (const Element* at : parent->children) {
    if (!at->id.empty() && at->id == id) {
      *child = at->Outer();
      return kXuiOk;
    }
  }
  return kNotFound;
}

int32_t uiXuiElementGetParent(uiXuiHandle element, uiXuiHandle* parent) {
  if (parent == nullptr) {
    return kXuiInvalidArg;
  }
  *parent = 0;
  const Element* at = AsElement(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  *parent = at->parent != nullptr ? at->parent->Outer() : 0;
  return kXuiOk;
}

int32_t uiXuiElementGetFirstChild(uiXuiHandle element, uiXuiHandle* child) {
  if (child == nullptr) {
    return kXuiInvalidArg;
  }
  *child = 0;
  const Element* at = AsElement(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  *child = at->children.empty() ? 0 : at->children.front()->Outer();
  return kXuiOk;
}

int32_t uiXuiElementGetLastChild(uiXuiHandle element, uiXuiHandle* child) {
  if (child == nullptr) {
    return kXuiInvalidArg;
  }
  *child = 0;
  const Element* at = AsElement(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  *child = at->children.empty() ? 0 : at->children.back()->Outer();
  return kXuiOk;
}

int32_t uiXuiElementGetNext(uiXuiHandle element, uiXuiHandle* next) {
  if (next == nullptr) {
    return kXuiInvalidArg;
  }
  *next = 0;
  const Element* at = AsElement(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  if (at->parent != nullptr && at->siblingIndex + 1 < at->parent->children.size()) {
    *next = at->parent->children[at->siblingIndex + 1]->Outer();
  }
  return kXuiOk;
}

const char16_t* uiXuiElementGetId(uiXuiHandle element) {
  const Element* at = AsElement(element);
  return at != nullptr && !at->id.empty() ? at->id.c_str() : nullptr;
}

// XuiElementAddChild(element, child): the child moved to the end of the element's children, told of its new parent.
int32_t uiXuiElementAddChild(uiXuiHandle element, uiXuiHandle child) {
  Element* parent = AsElement(element);
  Element* added = AsElement(child);
  if (parent == nullptr || added == nullptr) {
    return kXuiNoElement;
  }
  AddChild(parent, added);
  uiXuiMessage_s msg{};
  uint32_t data[3] = {};
  uiXuiMessageInit(&msg, kXmParentChanged);
  uiXuiMessageExtra(&msg, data, sizeof(data));
  data[0] = 1;
  data[2] = parent->Outer();
  Send(added, &msg);
  return kXuiOk;
}

// XuiElementIsDescendant(element, ancestor): 1 when the ancestor is above the element (or is it).
int32_t uiXuiElementIsDescendant(uiXuiHandle element, uiXuiHandle ancestor) {
  const Element* top = ElementOf(ancestor);
  for (const Element* at = ElementOf(element); at != nullptr && top != nullptr; at = at->parent) {
    if (at == top) {
      return 1;
    }
  }
  return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Transform, size, opacity, show
// ---------------------------------------------------------------------------------------------------------------------

void uiXuiElementSetShow(uiXuiHandle element, uint32_t show) {
  if (Element* at = AsElement(element)) {
    at->shown = show != 0;
  }
}

// XuiElementIsShown(element) (826D4E60): the element's own show state, as its XM_GET_SHOWSTATE answers it; whether the
// elements above it are shown does not matter. (Asking up the tree, as this did before, kept the front end's signpost
// name drawn under the star menu: with its parent hidden the name read as hidden already, so AvatarDisplay never hid
// it, and the UI system draws every scene it holds whatever its parent.)
int32_t uiXuiElementIsShown(uiXuiHandle element) {
  const Element* at = AsElement(element);
  return at != nullptr && at->shown ? 1 : 0;
}

void uiXuiElementGetPosition(uiXuiHandle element, ml::mlVec* position) {
  const Element* at = AsElement(element);
  *position = at != nullptr ? at->position : ml::mlVec{};
}

void uiXuiElementSetPosition(uiXuiHandle element, const ml::mlVec* position) {
  if (Element* at = AsElement(element)) {
    at->position = *position;
  }
}

// Native only: the element is placed by the game over something in the 3D world; it is drawn as a scene of its own,
// anchored in the middle (render/ui/ui_placement.h).
void uiXuiElementSetPlacedOverWorld(uiXuiHandle element) {
  if (Element* at = AsElement(element)) {
    at->placedOverWorld = true;
  }
}

void uiXuiElementGetScale(uiXuiHandle element, ml::mlVec* scale) {
  const Element* at = AsElement(element);
  *scale = at != nullptr ? at->scale : ml::mlVec{1.0f, 1.0f, 1.0f};
}

int32_t uiXuiElementSetScale(uiXuiHandle element, const ml::mlVec* scale) {
  Element* at = AsElement(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  at->scale = *scale;
  return kXuiOk;
}

void uiXuiElementGetRotation(uiXuiHandle element, ml::mlQuat* rotation) {
  const Element* at = AsElement(element);
  *rotation = at != nullptr ? at->rotation : ml::mlQuat{0.0f, 0.0f, 0.0f, 1.0f};
}

void uiXuiElementSetRotation(uiXuiHandle element, const ml::mlQuat* rotation) {
  if (Element* at = AsElement(element)) {
    at->rotation = *rotation;
  }
}

void uiXuiElementSetOpacity(uiXuiHandle element, float opacity) {
  if (Element* at = AsElement(element)) {
    at->opacity = opacity;
  }
}

void uiXuiElementGetBounds(uiXuiHandle element, float* width, float* height) {
  const Element* at = AsElement(element);
  *width = at != nullptr ? at->width : 0.0f;
  *height = at != nullptr ? at->height : 0.0f;
}

void uiXuiElementSetBounds(uiXuiHandle element, float width, float height) {
  uiXuiElementNotifySizeChanging(element, width, height, 3);
}

// XuiElementNotifySizeChanging(element, width, height, flags): the size set (bit 0 the width, bit 1 the height) and the
// element told with XM_SIZE (the old and new sizes).
void uiXuiElementNotifySizeChanging(uiXuiHandle element, float width, float height, uint32_t flags) {
  Element* at = AsElement(element);
  if (at == nullptr) {
    return;
  }
  uiXuiSize_s size{at->width, at->height, at->width, at->height};
  if ((flags & 1) != 0) {
    size.width = width;
  }
  if ((flags & 2) != 0) {
    size.height = height;
  }
  const float oldWidth = at->width;
  const float oldHeight = at->height;
  at->width = size.width;
  at->height = size.height;
  if (Element* visual = VisualOf(at)) {
    uiXuiElementNotifySizeChanging(visual->Outer(), at->width, at->height, 3);  // a visual is always its control's size
  }
  LayoutAnchored(at, oldWidth, oldHeight);
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, kXmSize);
  msg.data = &size;
  msg.dataSize = sizeof(size);
  Send(at, &msg);
}

// XuiElementGetFullXForm(element, xform): the element's transform to the screen, its own under every parent's.
void uiXuiElementGetFullXForm(uiXuiHandle element, ml::mlMtx44* xform) {
  const Element* at = AsElement(element);
  if (at == nullptr) {
    *xform = {};
    xform->m[0][0] = xform->m[1][1] = xform->m[2][2] = xform->m[3][3] = 1.0f;
    return;
  }
  *xform = LocalTransform(at);
  for (at = at->parent; at != nullptr; at = at->parent) {
    *xform = MultiplyMatrices(*xform, LocalTransform(at));
  }
}

void uiXuiElementSetDrawScale(uiXuiHandle element, float scale) {
  if (Element* at = AsElement(element)) {
    at->drawScale = scale;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Focus
// ---------------------------------------------------------------------------------------------------------------------

// XuiGetFocus(user): the element a user's focus is on (kXuiAnyUser: the any user slot), 0 for none.
uiXuiHandle uiXuiGetFocus(uint32_t user) {
  const Element* at = UserFocus(user);
  return at != nullptr ? at->Outer() : 0;
}

// XuiElementSetFocus(element, user): the user's focus moved to the element.
int32_t uiXuiElementSetFocus(uiXuiHandle element, uint32_t user) {
  Element* at = AsElement(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  SetUserFocus(at, user);
  return kXuiOk;
}

// XuiElementTreeHasFocus(element): 1 when any user's focus is on the element or under it.
int32_t uiXuiElementTreeHasFocus(uiXuiHandle element) {
  const Element* top = AsElement(element);
  if (top == nullptr) {
    return 0;
  }
  for (uint32_t user = 0; user <= 4; ++user) {
    for (const Element* at = UserFocus(user); at != nullptr; at = at->parent) {
      if (at == top) {
        return 1;
      }
    }
  }
  return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------------------------------------------------

// XuiControlGetVisual(control, visual) (826B2F20): the control's visual, its first child when that is an XuiVisual.
// E_INVALIDARG without out, kBadHandle when the handle is not a control, kNotFound without a visual.
int32_t uiXuiControlGetVisual(uiXuiHandle control, uiXuiHandle* visual) {
  if (visual == nullptr) {
    return kXuiInvalidArg;
  }
  *visual = 0;
  Element* at = AsControl(control);
  if (at == nullptr) {
    return kBadHandle;
  }
  const Element* found = VisualOf(at);
  if (found == nullptr) {
    return kNotFound;
  }
  *visual = found->Outer();
  return kXuiOk;
}

// XuiControlAttachVisual(control): the skin's visual of the control's Visual property made its first child (a control
// that has one keeps it). kNotFound when the skin has no visual of that name (or none is loaded), as XUI answered.
int32_t uiXuiControlAttachVisual(uiXuiHandle control) {
  Element* at = AsControl(control);
  if (at == nullptr) {
    return kBadHandle;
  }
  if (VisualOf(at) != nullptr) {
    return kXuiOk;
  }
  AttachVisual(at);
  return VisualOf(at) != nullptr ? kXuiOk : kNotFound;
}

// XuiControlSetEnable(control, enable) (0x82368730): XM_SET_ENABLESTATE sent to the control, so its class hears of the
// change first (a scene's OnSetEnabled: the alerts bar slides out and clears its subject line when disabled) and XUI's
// control then keeps the state and plays its visual (SourceMessage).
void uiXuiControlSetEnable(uiXuiHandle control, uint32_t enable) {
  if (AsControl(control) == nullptr) {
    return;
  }
  uint32_t data = enable;
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, kXmSetEnablestate);
  msg.data = &data;
  msg.dataSize = sizeof(data);
  uiXuiSendMessage(control, &msg);
}

int32_t uiXuiControlIsEnabled(uiXuiHandle control) {
  const Element* at = AsControl(control);
  return at != nullptr && at->enabled ? 1 : 0;
}

int32_t uiXuiControlSetText(uiXuiHandle control, const char16_t* text) {
  return SetText(AsControl(control), text);
}

const char16_t* uiXuiControlGetText(uiXuiHandle control) {
  const Element* at = AsControl(control);
  return at != nullptr ? at->text.c_str() : nullptr;
}

// XuiControlSetImagePath(control, path): the image the control's visual shows (XM_SET_SOURCE_IMAGE's default).
int32_t uiXuiControlSetImagePath(uiXuiHandle control, const char16_t* path) {
  Element* at = AsControl(control);
  if (at == nullptr) {
    return kBadHandle;
  }
  at->imagePath = path != nullptr ? std::u16string(path) : std::u16string();
  return kXuiOk;
}

// XuiControlPlayVisualRange(control, start, initial, end): XuiControlPlayVisualRangeEx with the range recursing.
int32_t uiXuiControlPlayVisualRange(uiXuiHandle control, const char16_t* start, const char16_t* initial, const char16_t* end) {
  return uiXuiControlPlayVisualRangeEx(control, start, initial, end, 1);
}

// XuiControlPlayVisualRangeEx(control, start, initial, end, recurse) (826B3030): the visual's timeline played from one
// named frame to another. The control's own error without a visual; E_INVALIDARG when a frame is not named in it or the
// initial frame is outside the range.
int32_t uiXuiControlPlayVisualRangeEx(uiXuiHandle control, const char16_t* start, const char16_t* initial, const char16_t* end, uint32_t recurse) {
  uiXuiHandle visual = 0;
  const int32_t result = uiXuiControlGetVisual(control, &visual);
  if (result < 0) {
    return result;
  }
  Element* at = ElementOf(visual);
  const uiXuiTimeline_s* timeline = TimelineOf(at);
  const int32_t from = timeline != nullptr && start != nullptr ? FindNamedFrame(timeline, start) : -1;
  const int32_t to = timeline != nullptr && end != nullptr ? FindNamedFrame(timeline, end) : -1;
  if (from < 0 || to < 0) {
    return kXuiInvalidArg;
  }
  const uint32_t first = timeline->namedFrames[static_cast<uint32_t>(from)].time;
  const uint32_t last = timeline->namedFrames[static_cast<uint32_t>(to)].time;
  uint32_t begin = first;
  if (initial != nullptr) {
    const int32_t middle = FindNamedFrame(timeline, initial);
    if (middle < 0) {
      return kXuiInvalidArg;
    }
    const uint32_t frame = timeline->namedFrames[static_cast<uint32_t>(middle)].time;
    begin = frame;
    if (frame < first || frame > last) {
      return kXuiInvalidArg;
    }
  }
  return uiXuiElementPlayTimeline(visual, static_cast<int32_t>(first), static_cast<int32_t>(begin), static_cast<int32_t>(last), 1, recurse);
}

namespace {

// A control's navigation properties by XUI's directions (XUI_CONTROL_NAVIGATE_UP, DOWN, LEFT, RIGHT: XUI's control
// keeps their paths at +28, +32, +20 and +24). The scene data keeps them as named string values, and
// XuiClass_Scene::_MeSetProperty changes them the same way.
constexpr const char16_t* kNavigationProps[] = {u"NavUp", u"NavDown", u"NavLeft", u"NavRight"};

// Xui::GetChildFromPath (8294A390): from the element, each part of the path (split at backslashes) a child of that id,
// ".." the parent. Null when a part names nothing.
Element* ChildFromPath(Element* from, std::u16string_view path) {
  Element* at = from;
  while (at != nullptr) {
    const size_t split = path.find(u'\\');
    const std::u16string_view part = path.substr(0, split);
    if (part == u"..") {
      at = at->parent;
    } else {
      Element* found = nullptr;
      for (Element* child : at->children) {
        if (!child->id.empty() && child->id == part) {
          found = child;
          break;
        }
      }
      at = found;
    }
    if (split == std::u16string_view::npos) {
      break;
    }
    path.remove_prefix(split + 1);
  }
  return at;
}

// Xui::_XuiControlGetNavigation(origin, control, direction, skipDisabled, skipHidden) (826B2168): the control's
// navigation path for the direction, looked up from its parent. A target that is not the origin and is hidden (when
// asked), disabled (when asked) or refuses the focus is passed over: the lookup goes on from it the same way. A control
// met again on the way answers nothing, as XUI's recursion flag (the control's +16 bit 0x10) does. XUI's focus recursion
// refusal (XuiElementGetDisableFocusRecursion) is not modelled, so only hidden and disabled targets are passed over.
uiXuiHandle ControlNavigation(const Element* origin, Element* control, uint32_t direction, bool skipDisabled, bool skipHidden, std::vector<const Element*>& walking) {
  if (control == nullptr || !ElementIsA(control, BuiltIn(BuiltInKind::kControl))) {
    return 0;
  }
  if (std::find(walking.begin(), walking.end(), control) != walking.end()) {
    return 0;
  }
  const NamedValue* path = FindValue(control, kNavigationProps[direction]);
  if (path == nullptr || path->value.type != kXuiPropTypeString || path->value.text == nullptr || path->value.text[0] == 0 || control->parent == nullptr) {
    return 0;
  }
  walking.push_back(control);
  uiXuiHandle result = 0;
  if (Element* target = ChildFromPath(control->parent, path->value.text)) {
    result = target->Outer();
    const bool passOver = (skipHidden && !target->shown) || (skipDisabled && !target->enabled);
    if (target != origin && passOver) {
      result = ControlNavigation(origin, target, direction, skipDisabled, skipHidden, walking);
    }
  }
  walking.pop_back();
  return result;
}

}  // namespace

// XuiControlGetNavigation(control, direction, skipDisabled, skipHidden) (Xui::_XuiControlGetNavigation with the control
// as its own origin): the control its navigation names that way (0 up, 1 down, 2 left, 3 right), 0 for none.
uiXuiHandle uiXuiControlGetNavigation(uiXuiHandle control, uint32_t direction, uint32_t skipDisabled, uint32_t skipHidden) {
  Element* at = AsControl(control);
  if (at == nullptr || direction >= std::size(kNavigationProps)) {
    return 0;
  }
  std::vector<const Element*> walking;
  return ControlNavigation(at, at, direction, skipDisabled != 0, skipHidden != 0, walking);
}

// Native only: a control's navigation (0 up, 1 down, 2 left, 3 right) set to a path from its parent (a sibling's id), as
// the scene data gives it and XuiClass_Scene::_MeSetProperty changes it; an empty path takes it away. For a page that
// lays its controls out again in code (the journal's garden space page, docs/native_budget.md 10.4).
void uiXuiControlSetNavigation(uiXuiHandle control, uint32_t direction, const char16_t* path) {
  Element* at = AsControl(control);
  if (at == nullptr || direction >= std::size(kNavigationProps)) {
    return;
  }
  uiXuiPropValue_s value{};
  uiXuiPropValueSetString(&value, path != nullptr ? path : u"");
  SetValue(at, kNavigationProps[direction], value);
  uiXuiPropValueClear(&value);
}

// Native only: the path a control's navigation names (0 up, 1 down, 2 left, 3 right), empty for none: what a page that
// lays its controls out again keeps to put back.
std::u16string uiXuiControlGetNavigationPath(uiXuiHandle control, uint32_t direction) {
  const Element* at = AsControl(control);
  if (at == nullptr || direction >= std::size(kNavigationProps)) {
    return {};
  }
  const NamedValue* path = FindValue(at, kNavigationProps[direction]);
  if (path == nullptr || path->value.type != kXuiPropTypeString) {
    return {};
  }
  return path->text;
}

namespace {

// A figure's nested property object by name (its Fill or Stroke), made when the figure has none (a figure made in code,
// uiXuiCreateObject), emptied for its new properties.
uiXuiPackageValue_s& FigureObject(Element* figure, const char16_t* name) {
  uiXuiPackageProp_s* found = nullptr;
  for (uiXuiPackageProp_s& prop : figure->objects) {
    if (prop.name == name && !prop.values.empty()) {
      found = &prop;
    }
  }
  if (found == nullptr) {
    figure->objects.push_back(uiXuiPackageProp_s{name, false, {uiXuiPackageValue_s{}}});
    found = &figure->objects.back();
  }
  uiXuiPackageValue_s& object = found->values.front();
  object.type = uiXuiPackageValueType::Object;
  object.object.clear();
  return object;
}

}  // namespace

// Native only: a figure's fill made a solid colour (ARGB); a figure without points draws as its box.
void uiXuiFigureSetFillColour(uiXuiHandle figure, uint32_t argb) {
  constexpr uint32_t kFillSolid = 1;
  Element* at = As(figure, BuiltInKind::kFigure);
  if (at == nullptr) {
    return;
  }
  uiXuiPackageValue_s& object = FigureObject(at, u"Fill");
  uiXuiPackageValue_s type;
  type.type = uiXuiPackageValueType::Integer;
  type.word = kFillSolid;
  uiXuiPackageValue_s colour;
  colour.type = uiXuiPackageValueType::Colour;
  colour.word = argb;
  object.object.push_back(uiXuiPackageProp_s{u"FillType", false, {type}});
  object.object.push_back(uiXuiPackageProp_s{u"FillColor", false, {colour}});
}

// A figure's fill texture path (inline on the console: XuiCopyString, sub_826AAA30, into the fill's +36, the texture
// file name, and bit 0 of its +152, the texture to load again): the Fill's TextureFileName replaced, its other
// properties kept, so a texture fill draws the new picture. `figure` is the figure's object, the runtime's Element.
void uiXuiFigureSetPath(void* figure, const char16_t* text) {
  auto* const element = static_cast<Element*>(figure);
  if (element == nullptr) {
    return;
  }
  uiXuiPackageProp_s* fill = nullptr;
  for (uiXuiPackageProp_s& prop : element->objects) {
    if (prop.name == u"Fill" && !prop.values.empty()) {
      fill = &prop;
    }
  }
  if (fill == nullptr) {
    element->objects.push_back(uiXuiPackageProp_s{u"Fill", false, {uiXuiPackageValue_s{}}});
    fill = &element->objects.back();
    fill->values.front().type = uiXuiPackageValueType::Object;
  }
  std::vector<uiXuiPackageProp_s>& properties = fill->values.front().object;
  std::erase_if(properties, [](const uiXuiPackageProp_s& prop) { return prop.name == u"TextureFileName"; });
  uiXuiPackageValue_s path;
  path.type = uiXuiPackageValueType::String;
  path.text = text != nullptr ? text : u"";
  properties.push_back(uiXuiPackageProp_s{u"TextureFileName", false, {std::move(path)}});
}

// XuiFigureSetStroke(figure, width, colour) (sub_826B4BF0): the figure's stroke given its width and colour (ARGB).
int32_t uiXuiFigureSetStroke(uiXuiHandle figure, float width, uint32_t argb) {
  Element* at = As(figure, BuiltInKind::kFigure);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  uiXuiPackageValue_s& object = FigureObject(at, u"Stroke");
  uiXuiPackageValue_s strokeWidth;
  strokeWidth.type = uiXuiPackageValueType::Float;
  strokeWidth.number = width;
  uiXuiPackageValue_s colour;
  colour.type = uiXuiPackageValueType::Colour;
  colour.word = argb;
  object.object.push_back(uiXuiPackageProp_s{u"StrokeWidth", false, {strokeWidth}});
  object.object.push_back(uiXuiPackageProp_s{u"StrokeColor", false, {colour}});
  return kXuiOk;
}

// ---------------------------------------------------------------------------------------------------------------------
// Texts and images
// ---------------------------------------------------------------------------------------------------------------------

int32_t uiXuiTextElementSetText(uiXuiHandle element, const char16_t* text) {
  return SetText(As(element, BuiltInKind::kText), text);
}

const char16_t* uiXuiTextElementGetText(uiXuiHandle element) {
  const Element* at = As(element, BuiltInKind::kText);
  return at != nullptr ? at->text.c_str() : nullptr;
}

void uiXuiImageElementSetImagePath(uiXuiHandle element, const char16_t* path) {
  if (Element* at = As(element, BuiltInKind::kImage)) {
    at->imagePath = path != nullptr ? std::u16string(path) : std::u16string();
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Lists and containers
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// An XUI container message with an int32_t block sent to a handle, the block's first words given; the block after the
// send, and the send's result. A handle that is no object fails the send with kBadHandle, as XuiSendMessage did.
template <size_t N>
int32_t SendWords(uiXuiHandle object, uint32_t id, int32_t (&data)[N]) {
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, id);
  msg.data = data;
  msg.dataSize = sizeof(data);
  return uiXuiSendMessage(object, &msg);
}

}  // namespace

// The XDK's list and container calls are messages to the list, which its class (the game's) and XUI's own XuiList
// answer (ui_lists.cpp): XuiContainerGetCurSel (826D4B40), XuiContainerSetCurSel (826D44A0), XuiContainerGetItemCount
// (826D4668), XuiListInsertItems (826D3EB8), XuiListDeleteItems (826D3E30) and CXuiList::GetItemControl.

// XuiListGetCurSel(list, item): the selected item's index (-1 for none) and the control showing it (0 for none).
int32_t uiXuiListGetCurSel(uiXuiHandle list, uiXuiHandle* item) {
  int32_t data[2] = {-1, 0};
  SendWords(list, kXmGetCurSel, data);
  if (item != nullptr) {
    *item = static_cast<uiXuiHandle>(data[1]);
  }
  return data[0];
}

// XuiListSetCurSel(list, index): XM_SET_CURSEL. The send's result.
int32_t uiXuiListSetCurSel(uiXuiHandle list, int32_t index) {
  int32_t data[2] = {index, 0};
  return SendWords(list, kXmSetCurSel, data);
}

// XuiListGetItemCount(list): the items the list's class counts (XM_GET_ITEMCOUNT_ALL, kind 0); 0 when the send fails or
// the answer is negative.
int32_t uiXuiListGetItemCount(uiXuiHandle list) {
  int32_t data[2] = {0, 0};
  if (SendWords(list, kXmGetItemCountAll, data) < 0) {
    return 0;
  }
  return std::max(data[1], 0);
}

// XuiListInsertItems(list, index, count): XM_INSERT_ITEMS. The list's class makes the items, XUI's list shows them.
int32_t uiXuiListInsertItems(uiXuiHandle list, int32_t index, int32_t count) {
  int32_t data[2] = {index, count};
  return SendWords(list, kXmInsertItems, data);
}

// XuiListDeleteItems(list, index, count): XM_DELETE_ITEMS.
int32_t uiXuiListDeleteItems(uiXuiHandle list, int32_t index, int32_t count) {
  int32_t data[2] = {index, count};
  return SendWords(list, kXmDeleteItems, data);
}

// XuiListGetItemControl(list, index): the control showing an item (XM_GET_ITEMCONTROL), 0 when none does.
uiXuiHandle uiXuiListGetItemControl(uiXuiHandle list, int32_t index) {
  int32_t data[2] = {index, 0};
  SendWords(list, kXmGetItemControl, data);
  return static_cast<uiXuiHandle>(data[1]);
}

int32_t uiXuiContainerGetCurSel(uiXuiHandle container, uiXuiHandle* item) {
  return uiXuiListGetCurSel(container, item);
}

int32_t uiXuiContainerSetCurSel(uiXuiHandle container, uiXuiHandle item) {
  return uiXuiListSetCurSel(container, static_cast<int32_t>(item));
}

int32_t uiXuiContainerGetItemControl(uiXuiHandle container, int32_t index, uiXuiHandle* item) {
  if (item == nullptr) {
    return kXuiInvalidArg;
  }
  *item = uiXuiListGetItemControl(container, index);
  return *item != 0 ? kXuiOk : kNotFound;
}

// XuiTabSceneGetCount(scene): the tab scene's child scenes.
uint32_t uiXuiTabSceneGetCount(uiXuiHandle scene) {
  const Element* at = As(scene, BuiltInKind::kTabScene);
  if (at == nullptr) {
    return 0;
  }
  const uiXuiClass_s* sceneClass = BuiltIn(BuiltInKind::kScene);
  return static_cast<uint32_t>(std::count_if(at->children.begin(), at->children.end(), [&](const Element* child) { return ElementIsA(child, sceneClass); }));
}

// The html controls (uiXuiHtml*) are ui_html.cpp's.

// ---------------------------------------------------------------------------------------------------------------------
// Video
// ---------------------------------------------------------------------------------------------------------------------

// The video element class is one of the built in classes natively.
int32_t uiXuiVideoRegister() {
  return kXuiOk;
}

void uiXuiVideoUnregister() {}

namespace {

// The video elements given a player, by handle (an element destroyed since drops out at its lookup).
std::vector<uiXuiHandle>& VideoElements() {
  static std::vector<uiXuiHandle> videos;
  return videos;
}

// S_FALSE from a player's render: it has no further frame (the movie ended, its status callback told).
constexpr uint32_t kNoMoreFrames = 1;

}  // namespace

int32_t uiXuiVideoSetPlayer(uiXuiHandle video, movie::xmvPlayer_s* player) {
  Element* at = As(video, BuiltInKind::kVideo);
  if (at == nullptr) {
    return kBadHandle;
  }
  at->videoPlayer = player;
  std::vector<uiXuiHandle>& videos = VideoElements();
  if (player != nullptr && std::find(videos.begin(), videos.end(), video) == videos.end()) {
    videos.push_back(video);
  }
  return kXuiOk;
}

// uiXuiVideoDrawFrames(): XUI's video control rendered its player's next frame into its own box each time it drew, and
// the player's status callback told the video's scene when the movie ended. The UI system's draw calls this before the
// scenes draw: each video element's player renders its next frame into its planes, which the element draws in its
// place in the render walk (ui_drawing.cpp, game/render/render_movie.h); one with no further frame is let go of (its
// scene releases it). Native only.
void uiXuiVideoDrawFrames() {
  std::vector<uiXuiHandle>& videos = VideoElements();
  const std::vector<uiXuiHandle> drawing = videos;
  for (const uiXuiHandle video : drawing) {
    Element* at = As(video, BuiltInKind::kVideo);
    if (at == nullptr || at->videoPlayer == nullptr) {
      std::erase(videos, video);
      continue;
    }
    render::renderMovieDrawnByUi(at->videoPlayer);
    if (platform::XmvPlayerRenderNextFrame(at->videoPlayer) == kNoMoreFrames) {
      // The end's callback may have closed the video's scene, the element with it.
      if (Element* left = As(video, BuiltInKind::kVideo)) {
        left->videoPlayer = nullptr;
      }
      std::erase(videos, video);
    }
  }
}

}  // namespace detip::native::ui

// ui, lists: XUI's own list (XuiList, Xui::XuiListElement), the controls that show its items (XuiListItem), its
// scroll ends (XuiScrollEnd) and the part of XuiControl that finds a list's item controls and moves its focus with the
// pad. The game's list classes (XuiClassList_c and the classes over it) keep the items: their texts, images, checks and
// count; XUI's list only shows them. It does what Xui::XuiListElement::ObjectProc (826C8300) and its helpers did:
//
// - The parts. A list's visual in the skin holds an item template (its first XuiListItem, or the first one in a group
//   with Id ListItemGroup), its scroll ends and scroll bar. GenerateListParts (826C76B0) takes them out of the visual:
//   the template is read and destroyed, the other parts become the list's own children. LayoutListParts (826C6D30)
//   then makes as many item controls from the template as fit in the list, one after another by the template's Layout
//   (vertical, horizontal or a grid), its InterItemSpacing between them; they are hidden until they show an item.
// - The items. Each item control shows the item of its item association (XuiControl's +12): the top item plus its
//   place. RefreshListOnItemOrDataCountChange (826C5660) asks the list's class for the item count whenever items are
//   inserted or deleted and gives each control its item, shows the controls that have one and hides the rest.
// - The selection. XM_SET_CURSEL moves the selection; the control showing it takes the focus when the list has it,
//   else plays its NormalSel range; the change is bubbled from the list as XM_NOTIFY (selection changed), which the
//   game's list classes hand on. XM_SET_TOPITEM scrolls: the controls show the items from the new top on.
// - The pad. A list item that is told a direction (XM_CONTROL_NAVIGATE, from XuiControl's XM_KEYDOWN) hands it to its
//   list, which moves the selection a row or column and scrolls at the ends; at the list's ends the scene's navigation
//   decides.
// - The sources. A presenter of an item control's visual asks the control for its text or image; the control asks its
//   list's class for the item's (XM_GET_SOURCE_TEXT and XM_GET_SOURCE_IMAGE with the item and the presenter's
//   DataAssociation).
//
// Left out, as no list of the game uses them: the selected size and item size override (SelectedSize,
// KeepSizeUnfocused), smooth scrolling, the wrapping layouts (2 and 3, which XUI's own LayoutListParts refuses), the
// scroll bar's item data, the margins kept with the list's flag 4 and the watermark's behaviour (it is kept as a part).

#include <algorithm>
#include <cmath>
#include <memory>

#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui::runtime {

// The layouts of a list item's Layout property (XuiListItemElement's +4).
enum class ListLayout : uint32_t { kVertical = 0, kHorizontal = 1, kVerticalWrap = 2, kHorizontalWrap = 3, kRowsGrid = 4, kColumnsGrid = 5 };

struct ListState {
  // The parts taken out of the list's visual, children of the list now (+32 to +48).
  uiXuiHandle scrollDown = 0;
  uiXuiHandle scrollUp = 0;
  uiXuiHandle scrollBar = 0;
  uiXuiHandle itemGroup = 0;   // the group the item controls are laid out in; the list itself without one
  uiXuiHandle watermark = 0;
  bool generated = false;      // the parts were made from the list's current visual

  // The item template, from the skin's visual (the node is looked up again by the visual's name when it is needed).
  ListLayout layout = ListLayout::kVertical;  // +160
  ml::mlVec itemPosition{0.0f, 0.0f, 0.0f};  // +144 the first item's place in the container
  float itemWidth = 0.0f;      // +52 the template's size, which places the items
  float itemHeight = 0.0f;     // +56
  float spacingX = 0.0f;       // +88 InterItemSpacing
  float spacingY = 0.0f;       // +84
  float marginRight = 0.0f;    // +136 the visual's room right of the template, which a stretched item keeps
  float marginBottom = 0.0f;   // +140
  uint32_t anchor = 0;         // +156 the template's Anchor without the sides its layout moves items along
  bool checkable = false;      // +4 the template's Checkable
  int32_t rows = 1;            // +224 the rows of controls
  int32_t columns = 1;         // +228 the columns of controls

  std::vector<uiXuiHandle> controls;  // +176, +172 the item controls, the top item's first
  int32_t focusIndex = -1;     // +220 the control showing the selection, -1 when none does
  int32_t top = -1;            // +232 the item the first control shows
  int32_t curSel = -1;         // +236 the selection
  int32_t count = 0;           // +240 the items, as the list's class last counted them
  bool focusMoving = false;    // +244 bit 1: the list itself takes the focus from one of its items
};

namespace {

// XUI's anchor sides (XuiElement's Anchor).
constexpr uint32_t kAnchorLeft = 1, kAnchorTop = 2, kAnchorRight = 4, kAnchorBottom = 8;

// The directions of XM_CONTROL_NAVIGATE (XUI_CONTROL_NAVIGATE_*).
constexpr uint32_t kNavigateUp = 0, kNavigateDown = 1, kNavigateLeft = 2, kNavigateRight = 3;

// The XM_GET_ITEMCOUNT_ALL kinds XUI's list answers itself (kind 0, all items, is the list's class's).
constexpr int32_t kCountVisible = 1, kCountControls = 3, kCountAcross = 4, kCountDown = 5;

// XM_GET_ITEMENABLE and XM_GET_ITEMCHECK, asked of the list's class (XUI's list answers the first with 1).
constexpr uint32_t kXmGetItemEnableId = 2024;
constexpr uint32_t kXmGetItemCheckId = 2019;
constexpr uint32_t kXmSetItemEnableId = 2025;

// The pad keys XUI's _XuiClassifyKey (826B2910) turns into directions and pages (VK_PAD_*).
constexpr uint32_t kPadDpadUp = 22544, kPadDpadDown = 22545, kPadDpadLeft = 22546, kPadDpadRight = 22547;
constexpr uint32_t kPadThumbUp = 22560, kPadThumbDown = 22561, kPadThumbRight = 22562, kPadThumbLeft = 22563;
constexpr uint32_t kPadLeftShoulder = 22534, kPadRightShoulder = 22535;
constexpr uint32_t kKeyFlagIgnored = 8;  // a keystroke flag _XuiClassifyKey turns away

enum class KeyClass { kNone, kLeft, kRight, kUp, kDown, kPageUp, kPageDown };

// The key data of XM_KEYDOWN (XUIMessageInput, ui_input.cpp).
struct KeyData {
  uint32_t keyCode;
  uint16_t character;
  uint16_t unused;
  uint32_t flags;
  uint8_t user;
  uint8_t pad[3];
};

KeyClass ClassifyKey(const KeyData& key) {
  if ((key.flags & kKeyFlagIgnored) != 0) {
    return KeyClass::kNone;
  }
  switch (key.keyCode) {
    case kPadDpadLeft:
    case kPadThumbLeft:
      return KeyClass::kLeft;
    case kPadDpadRight:
    case kPadThumbRight:
      return KeyClass::kRight;
    case kPadDpadUp:
    case kPadThumbUp:
      return KeyClass::kUp;
    case kPadDpadDown:
    case kPadThumbDown:
      return KeyClass::kDown;
    case kPadLeftShoulder:
      return KeyClass::kPageUp;
    case kPadRightShoulder:
      return KeyClass::kPageDown;
    default:
      return KeyClass::kNone;
  }
}

ListState& StateOf(Element* list) {
  if (list->list == nullptr) {
    list->list = std::make_shared<ListState>();
  }
  return *list->list;
}

bool IsHorizontalLayout(ListLayout layout) {
  return layout == ListLayout::kHorizontal || layout == ListLayout::kHorizontalWrap || layout == ListLayout::kColumnsGrid;
}

// The controls a move of one row (or column, for the horizontal layouts) passes over (+228, or +224 across).
int32_t PerLine(const ListState& state) {
  return IsHorizontalLayout(state.layout) ? state.rows : state.columns;
}

int32_t ControlCount(const ListState& state) {
  return static_cast<int32_t>(state.controls.size());
}

// CountVisible (826C7F38) without an item size override: the controls showing an item.
int32_t CountVisible(const ListState& state) {
  return std::min(state.count, ControlCount(state));
}

// IsLastItemVisible (826C8078).
bool LastItemVisible(const ListState& state) {
  return state.top + ControlCount(state) >= state.count;
}

// GetTopLimitForItemSizeOverride (826C8180): the last top item that still fills the controls, a whole line.
int32_t TopLimit(const ListState& state) {
  int32_t limit = state.count - ControlCount(state);
  const int32_t perLine = PerLine(state);
  if (perLine > 0 && limit % perLine != 0) {
    limit += perLine - limit % perLine;
  }
  return std::max(limit, 0);
}

Element* VisualElementOf(Element* control) {
  if (control == nullptr || control->children.empty()) {
    return nullptr;
  }
  Element* first = control->children.front();
  return ElementIsA(first, BuiltIn(BuiltInKind::kVisual)) ? first : nullptr;
}

// XuiListItemElement::GetParentList (826C4C90): the first list above an element.
Element* ParentList(const Element* element) {
  for (Element* at = element != nullptr ? element->parent : nullptr; at != nullptr; at = at->parent) {
    if (ElementIsA(at, BuiltIn(BuiltInKind::kList))) {
      return at;
    }
  }
  return nullptr;
}

// The element the item controls are laid out in: the item group, else the list.
Element* ContainerOf(Element* list, const ListState& state) {
  Element* group = ElementOf(state.itemGroup);
  return group != nullptr ? group : list;
}

// A message with an int32_t block sent to an element's outer level; the block after the send.
template <size_t N>
int32_t SendWords(Element* element, uint32_t id, int32_t (&data)[N]) {
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, id);
  msg.data = data;
  msg.dataSize = sizeof(data);
  return Send(element, &msg);
}

void SetTopItem(Element* list, int32_t top) {
  int32_t data[1] = {top};
  SendWords(list, kXmSetTopItem, data);
}

void SetCurSel(Element* list, int32_t item) {
  int32_t data[2] = {item, 0};
  SendWords(list, kXmSetCurSel, data);
}

// XuiListIsItemEnabled (826D4370) and XuiListIsItemChecked (826D4408): asked of the list's class.
bool ItemEnabled(Element* list, int32_t item) {
  int32_t data[2] = {item, 0};
  SendWords(list, kXmGetItemEnableId, data);
  return data[1] != 0;
}

bool ItemChecked(Element* list, int32_t item) {
  int32_t data[2] = {item, 0};
  SendWords(list, kXmGetItemCheckId, data);
  return data[1] != 0;
}

// XuiControlSetScrollEndState (826D46C8).
void SetScrollEndState(uiXuiHandle scrollEnd, int32_t state) {
  if (Element* at = ElementOf(scrollEnd)) {
    int32_t data[1] = {state};
    SendWords(at, kXmSetScrollEndState, data);
  }
}

void SetControlEnabled(Element* control, bool enabled) {
  if (control->enabled != enabled) {
    uiXuiControlSetEnable(control->Outer(), enabled ? 1u : 0u);
  }
}

// XuiControlPlayVisual (826D4F20): the control's visual shows its state as it is.
void PlayVisual(uiXuiHandle control) {
  PlayControlVisual(ElementOf(control), ControlVisualCause::kRefresh);
}

// XuiCheckboxSetCheck (826D4FE0, XM_SET_CHECK in Xui::XuiCheckboxCommon::ObjectProc): the control's check state set,
// its visual played again when the state changes.
void SetControlChecked(Element* control, bool checked) {
  if (control->checked != checked) {
    control->checked = checked;
    PlayVisual(control->Outer());
  }
}

// The template's properties, read from its node as XUI read them from the template object.
const uiXuiPackageValue_s* NodeValue(const uiXuiPackageNode_s& node, std::u16string_view name) {
  const uiXuiPackageProp_s* prop = node.Find(name);
  return prop != nullptr && !prop->indexed && !prop->values.empty() ? &prop->values.front() : nullptr;
}

float NodeFloat(const uiXuiPackageNode_s& node, std::u16string_view name, float fallback) {
  const uiXuiPackageValue_s* value = NodeValue(node, name);
  return value != nullptr && value->type == uiXuiPackageValueType::Float ? value->number : fallback;
}

uint32_t NodeWord(const uiXuiPackageNode_s& node, std::u16string_view name, uint32_t fallback) {
  const uiXuiPackageValue_s* value = NodeValue(node, name);
  return value != nullptr && (value->type == uiXuiPackageValueType::Integer || value->type == uiXuiPackageValueType::Bool) ? value->word : fallback;
}

ml::mlVec NodeVector(const uiXuiPackageNode_s& node, std::u16string_view name) {
  const uiXuiPackageValue_s* value = NodeValue(node, name);
  if (value == nullptr || value->type != uiXuiPackageValueType::Vector) {
    return ml::mlVec{0.0f, 0.0f, 0.0f};
  }
  return ml::mlVec{value->vector[0], value->vector[1], value->vector[2]};
}

std::u16string_view NodeId(const uiXuiPackageNode_s& node) {
  const uiXuiPackageValue_s* value = NodeValue(node, u"Id");
  return value != nullptr && value->type == uiXuiPackageValueType::String ? std::u16string_view(value->text) : std::u16string_view();
}

// The class a node is made as (its ClassOverride when that is registered, as MakeTree makes it).
bool NodeIsA(const uiXuiPackageNode_s& node, BuiltInKind kind) {
  uiXuiClass_s* xuiClass = nullptr;
  if (const uiXuiPackageValue_s* override = NodeValue(node, u"ClassOverride"); override != nullptr && override->type == uiXuiPackageValueType::String) {
    xuiClass = uiXuiFindClass(override->text.c_str());
  }
  if (xuiClass == nullptr) {
    xuiClass = uiXuiFindClass(node.className.c_str());
  }
  return xuiClass != nullptr && IsA(xuiClass, BuiltIn(kind));
}

constexpr char16_t kItemGroupId[] = u"ListItemGroup";
constexpr char16_t kWatermarkId[] = u"ListWatermark";

// The item template of a list's visual: its first list item, or the first list item of its ListItemGroup.
const uiXuiPackageNode_s* FindTemplate(const uiXuiPackageNode_s& visual) {
  for (const uiXuiPackageNode_s& child : visual.children) {
    if (NodeIsA(child, BuiltInKind::kListItem)) {
      return &child;
    }
    if (NodeId(child) == kItemGroupId) {
      for (const uiXuiPackageNode_s& inGroup : child.children) {
        if (NodeIsA(inGroup, BuiltInKind::kListItem)) {
          return &inGroup;
        }
      }
    }
  }
  return nullptr;
}

// The number of items that fit along `room` (LayoutListParts): a part item counts when all of it but its spacing fits.
int32_t FitCount(float room, float size, float spacing) {
  const float step = size + spacing;
  if (step <= 0.0f) {
    return 1;
  }
  const float slots = room / step;
  float whole = 0.0f;
  const float part = std::modf(slots, &whole);
  return static_cast<int32_t>(part * step < size ? std::floor(slots) : std::ceil(slots));
}

// GetItemSizeAndPosition (826C5B28) without a selected size: where the control at `index` goes in the container.
ml::mlVec ItemPosition(const ListState& state, int32_t index) {
  ml::mlVec at = state.itemPosition;
  const float stepX = state.itemWidth + state.spacingX;
  const float stepY = state.itemHeight + state.spacingY;
  switch (state.layout) {
    case ListLayout::kVertical:
      at.y += stepY * static_cast<float>(index);
      break;
    case ListLayout::kHorizontal:
      at.x += stepX * static_cast<float>(index);
      break;
    case ListLayout::kRowsGrid:
      at.x += stepX * static_cast<float>(index % state.columns);
      at.y += stepY * static_cast<float>(index / state.columns);
      break;
    case ListLayout::kColumnsGrid:
      at.x += stepX * static_cast<float>(index / state.rows);
      at.y += stepY * static_cast<float>(index % state.rows);
      break;
    default:
      break;
  }
  return at;
}

// An item control's place and size: its slot of the layout, stretched along the sides its anchor keeps to the container
// (XuiElementLayoutWithParent on the template's anchor, the sides its layout moves items along taken away).
void PlaceControl(Element* control, const ListState& state, int32_t index, const Element* container) {
  control->position = ItemPosition(state, index);
  float width = state.itemWidth;
  float height = state.itemHeight;
  if ((state.anchor & (kAnchorLeft | kAnchorRight)) == (kAnchorLeft | kAnchorRight)) {
    width = container->width - state.itemPosition.x - state.marginRight;
  }
  if ((state.anchor & (kAnchorTop | kAnchorBottom)) == (kAnchorTop | kAnchorBottom)) {
    height = container->height - state.itemPosition.y - state.marginBottom;
  }
  uiXuiElementNotifySizeChanging(control->Outer(), std::max(width, 1.0f), std::max(height, 1.0f), 3);
}

// How many controls fit (LayoutListParts, LayoutListPartsOnResize): the rows and columns by the layout.
void CountControls(ListState& state, const Element* container) {
  const float roomDown = container->height - state.itemPosition.y;
  const float roomAcross = container->width - state.itemPosition.x;
  state.rows = 1;
  state.columns = 1;
  switch (state.layout) {
    case ListLayout::kVertical:
      state.rows = FitCount(roomDown, state.itemHeight, state.spacingY);
      break;
    case ListLayout::kHorizontal:
      state.columns = FitCount(roomAcross, state.itemWidth, state.spacingX);
      break;
    case ListLayout::kRowsGrid:
    case ListLayout::kColumnsGrid:
      state.rows = FitCount(roomDown, state.itemHeight, state.spacingY);
      state.columns = FitCount(roomAcross, state.itemWidth, state.spacingX);
      break;
    default:
      break;
  }
  state.rows = std::max(state.rows, 1);
  state.columns = std::max(state.columns, 1);
}

void DestroyControls(ListState& state) {
  for (const uiXuiHandle control : state.controls) {
    Destroy(ElementOf(control));
  }
  state.controls.clear();
  state.focusIndex = -1;
}

// AddListItem (826C6250): a control made from the template (initialised as XUI made it, with its visual), placed,
// hidden, and added to the container.
bool AddControl(Element* list, ListState& state, const uiXuiPackageNode_s& itemTemplate, int32_t index) {
  Element* control = MakeTree(itemTemplate, "skin");
  if (control == nullptr) {
    return false;
  }
  SendInitialization(control, 0, nullptr);
  Element* container = ContainerOf(list, state);
  PlaceControl(control, state, index, container);
  control->shown = false;
  uiXuiElementAddChild(container->Outer(), control->Outer());
  state.controls.push_back(control->Outer());
  return true;
}

// DestroyListParts (826C7500): the item controls and the parts destroyed; a focus inside the list goes to the list,
// unless the list itself is going (its focus is forgotten with it).
void DestroyParts(Element* list, ListState& state, bool listGoing = false) {
  if (Element* focus = TreeFocus(list); !listGoing && focus != nullptr && focus != list) {
    state.focusMoving = true;
    SetUserFocus(list, FocusUserOf(focus));
    state.focusMoving = false;
  }
  DestroyControls(state);
  for (uiXuiHandle* part : {&state.scrollDown, &state.scrollUp, &state.scrollBar, &state.itemGroup, &state.watermark}) {
    Destroy(ElementOf(*part));
    *part = 0;
  }
  state.generated = false;
}

void Refresh(Element* list, ListState& state);

// GenerateListParts (826C76B0) and LayoutListParts (826C6D30): the parts taken out of the list's visual, the template
// read and destroyed, the item controls made. Without a visual, a template or with a layout XUI refuses, the list has
// no parts and no item controls, as in XUI.
void GenerateParts(Element* list, ListState& state) {
  DestroyParts(list, state);
  state.generated = true;
  Element* visual = VisualElementOf(list);
  const uiXuiPackageNode_s* visualNode = visual != nullptr ? FindVisual(list->visualName) : nullptr;
  const uiXuiPackageNode_s* itemTemplate = visualNode != nullptr ? FindTemplate(*visualNode) : nullptr;
  if (itemTemplate == nullptr) {
    return;
  }
  // The parts among the visual's children, as GenerateListParts finds them.
  Element* templateElement = nullptr;
  std::vector<Element*> visualChildren = visual->children;
  for (Element* child : visualChildren) {
    if (ElementIsA(child, BuiltIn(BuiltInKind::kScrollEnd))) {
      const NamedValue* direction = FindValue(child, u"Direction");
      const uint32_t way = direction != nullptr ? direction->value.value : 0;
      uiXuiHandle& slot = way == 0 || way == 2 ? state.scrollUp : state.scrollDown;
      if (slot == 0) {
        slot = child->Outer();
      }
    } else if (ElementIsA(child, BuiltIn(BuiltInKind::kScrollBar))) {
      if (state.scrollBar == 0) {
        state.scrollBar = child->Outer();
      }
    } else if (child->id == kWatermarkId) {
      state.watermark = child->Outer();
    } else if (templateElement == nullptr && child->id == kItemGroupId) {
      state.itemGroup = child->Outer();
      for (Element* inGroup : child->children) {
        if (ElementIsA(inGroup, BuiltIn(BuiltInKind::kListItem))) {
          templateElement = inGroup;
          break;
        }
      }
    } else if (templateElement == nullptr && ElementIsA(child, BuiltIn(BuiltInKind::kListItem))) {
      templateElement = child;
    }
  }
  for (const uiXuiHandle part : {state.scrollUp, state.scrollDown, state.scrollBar, state.itemGroup, state.watermark}) {
    if (Element* at = ElementOf(part)) {
      Unlink(at);
    }
  }
  if (templateElement != nullptr) {
    Destroy(templateElement);
  }

  // The template: its layout, place, size and spacing; the room the visual leaves right of and below it, which a
  // stretched item keeps.
  state.layout = static_cast<ListLayout>(NodeWord(*itemTemplate, u"Layout", 0));
  state.itemPosition = NodeVector(*itemTemplate, u"Position");
  state.itemWidth = std::max(NodeFloat(*itemTemplate, u"Width", 1.0f), 1.0f);
  state.itemHeight = std::max(NodeFloat(*itemTemplate, u"Height", 1.0f), 1.0f);
  const ml::mlVec spacing = NodeVector(*itemTemplate, u"InterItemSpacing");
  state.spacingX = std::max(spacing.x, 0.0f);
  state.spacingY = std::max(spacing.y, 0.0f);
  state.checkable = NodeWord(*itemTemplate, u"Checkable", 0) != 0;
  if (state.itemGroup != 0) {
    state.marginRight = 0.0f;
    state.marginBottom = 0.0f;
  } else {
    state.marginRight = NodeFloat(*visualNode, u"Width", list->width) - (state.itemPosition.x + state.itemWidth);
    state.marginBottom = NodeFloat(*visualNode, u"Height", list->height) - (state.itemPosition.y + state.itemHeight);
  }
  state.anchor = NodeWord(*itemTemplate, u"Anchor", 0);
  switch (state.layout) {
    case ListLayout::kVertical:
      state.anchor &= ~(kAnchorTop | kAnchorBottom);
      break;
    case ListLayout::kHorizontal:
      state.anchor &= ~(kAnchorLeft | kAnchorRight);
      break;
    case ListLayout::kRowsGrid:
    case ListLayout::kColumnsGrid:
      state.anchor = 0;
      break;
    default:
      // The wrapping layouts: LayoutListParts fails (E_UNEXPECTED) and the parts are destroyed.
      DestroyParts(list, state);
      state.generated = true;
      return;
  }

  if (Element* group = ElementOf(state.itemGroup)) {
    AddChild(list, group);
  }
  CountControls(state, ContainerOf(list, state));
  const int32_t controls = state.rows * state.columns;
  for (int32_t index = 0; index < controls; ++index) {
    if (!AddControl(list, state, *itemTemplate, index)) {
      break;
    }
  }
  for (const uiXuiHandle part : {state.scrollUp, state.scrollDown, state.scrollBar, state.watermark}) {
    if (Element* at = ElementOf(part)) {
      AddChild(list, at);
    }
  }
  Refresh(list, state);
}

// The parts made when the list first needs them (XUI made them as the list's visual was attached, at its first render
// or insert); the visual is attached natively as the list is made.
void EnsureParts(Element* list, ListState& state) {
  if (!state.generated && VisualElementOf(list) != nullptr) {
    GenerateParts(list, state);
  }
}

// The scroll ends after a scroll: the down end while items are below the controls, the up end while items are above
// them; 2 (scrolling) on the end the list scrolls towards.
void UpdateScrollEnds(const ListState& state, bool forward) {
  if (state.scrollDown != 0) {
    SetScrollEndState(state.scrollDown, LastItemVisible(state) ? 0 : (forward ? 2 : 1));
  }
  if (state.scrollUp != 0) {
    SetScrollEndState(state.scrollUp, state.top > 0 ? (forward ? 1 : 2) : 0);
  }
}

// RefreshListOnItemOrDataCountChange (826C5660): the count asked of the list's class again and the controls given
// their items.
void Refresh(Element* list, ListState& state) {
  const int32_t old = state.count;
  state.count = uiXuiListGetItemCount(list->Outer());
  if (state.count == 0) {
    state.top = -1;
    state.curSel = -1;
    state.focusIndex = -1;
    for (const uiXuiHandle handle : state.controls) {
      if (Element* control = ElementOf(handle)) {
        control->itemAssociation = -1;
        control->shown = false;
      }
    }
    SetScrollEndState(state.scrollDown, 0);
    SetScrollEndState(state.scrollUp, 0);
    return;
  }
  if (old == 0) {
    SetTopItem(list, 0);
    SetCurSel(list, 0);
    return;
  }
  if (state.curSel >= state.count) {
    state.curSel = -1;
    state.focusIndex = -1;
  }
  const int32_t limit = TopLimit(state);
  if (state.top > limit) {
    SetTopItem(list, limit);
    return;
  }
  Element* focus = TreeFocus(list);
  const bool listEnabled = list->enabled;
  for (int32_t index = 0; index < ControlCount(state); ++index) {
    Element* control = ElementOf(state.controls[static_cast<size_t>(index)]);
    if (control == nullptr) {
      continue;
    }
    const int32_t item = state.top + index;
    if (item >= state.count) {
      control->itemAssociation = -1;
      control->shown = false;
      continue;
    }
    control->itemAssociation = item;
    if (!control->shown) {
      control->shown = true;
      PlayVisual(control->Outer());
    }
    if (state.checkable) {
      SetControlChecked(control, ItemChecked(list, item));
    }
    SetControlEnabled(control, listEnabled && ItemEnabled(list, item));
    if (item != state.curSel) {
      continue;
    }
    const int32_t oldFocus = state.focusIndex;
    state.focusIndex = index;
    if (focus == list) {
      SetUserFocus(control, FocusUserOf(focus));
    } else if (focus == nullptr || !IsDescendant(list, focus)) {
      if (oldFocus != index) {
        PlayVisual(control->Outer());
        if (oldFocus >= 0 && oldFocus < ControlCount(state)) {
          PlayVisual(state.controls[static_cast<size_t>(oldFocus)]);
        }
      }
    }
  }
  UpdateScrollEnds(state, false);
}

// The list's XM_SET_TOPITEM (in Xui::XuiListElement::ObjectProc): the controls show the items from `top` on (kept to
// the last top that fills them, a whole line), the selection's control takes the focus when the list has it.
void OnSetTopItem(Element* list, ListState& state, int32_t* data) {
  if (data[0] < 0) {
    return;
  }
  if (state.count == 0) {
    data[0] = -1;
    return;
  }
  if (data[0] == state.top) {
    return;
  }
  data[0] = std::min(data[0], TopLimit(state));
  const int32_t perLine = PerLine(state);
  if (perLine > 0) {
    data[0] -= data[0] % perLine;
  }
  if (data[0] == state.top) {
    return;
  }
  const bool forward = data[0] > state.top;
  state.top = data[0];
  const int32_t visible = CountVisible(state);
  state.focusIndex = state.curSel >= state.top && state.curSel < state.top + visible ? state.curSel - state.top : -1;
  const bool listEnabled = list->enabled;
  for (int32_t index = 0; index < ControlCount(state); ++index) {
    Element* control = ElementOf(state.controls[static_cast<size_t>(index)]);
    if (control == nullptr) {
      continue;
    }
    const int32_t item = state.top + index;
    if (item >= state.count) {
      control->itemAssociation = -1;
      control->shown = false;
      continue;
    }
    control->itemAssociation = item;
    control->shown = true;
    if (state.checkable) {
      SetControlChecked(control, ItemChecked(list, item));
    }
    SetControlEnabled(control, listEnabled && ItemEnabled(list, item));
  }
  Element* focus = TreeFocus(list);
  if (state.focusIndex == -1) {
    if (focus != nullptr && focus != list) {
      state.focusMoving = true;
      SetUserFocus(list, FocusUserOf(focus));
      state.focusMoving = false;
    }
  } else if (focus != nullptr) {
    Element* control = ElementOf(state.controls[static_cast<size_t>(state.focusIndex)]);
    if (control != nullptr && focus != control) {
      SetUserFocus(control, FocusUserOf(focus));
    }
  }
  UpdateScrollEnds(state, forward);
}

// The list's XM_SET_CURSEL: the selection moved (kept to the items), its control given the focus the list holds, or its
// NormalSel shown when the focus is elsewhere; the change bubbled.
void OnSetCurSel(Element* list, ListState& state, int32_t* data) {
  if (data[0] < 0) {
    data[0] = -1;
  }
  if (data[0] >= state.count) {
    data[0] = state.count - 1;
  }
  if (state.curSel == data[0]) {
    return;
  }
  const int32_t old = state.curSel;
  const int32_t oldFocus = state.focusIndex;
  state.curSel = data[0];
  state.focusIndex = state.curSel >= state.top && state.curSel < state.top + CountVisible(state) ? state.curSel - state.top : -1;
  if (!state.controls.empty()) {
    Element* focus = TreeFocus(list);
    Element* control = state.focusIndex >= 0 ? ElementOf(state.controls[static_cast<size_t>(state.focusIndex)]) : nullptr;
    if (focus == list) {
      if (control != nullptr) {
        SetUserFocus(control, FocusUserOf(focus));
      }
    } else if (focus != nullptr) {
      if (control == nullptr) {
        state.focusMoving = true;
        SetUserFocus(list, FocusUserOf(focus));
        state.focusMoving = false;
      } else {
        SetUserFocus(control, FocusUserOf(focus));
      }
    } else {
      if (oldFocus >= 0 && oldFocus < ControlCount(state)) {
        PlayVisual(state.controls[static_cast<size_t>(oldFocus)]);
      }
      if (control != nullptr) {
        PlayVisual(control->Outer());
      }
    }
  }
  BubbleSelChanged(list, state.curSel, old);
}

// The list's XM_CONTROL_NAVIGATE for one of its item controls: the selection moved a line (or along a grid's line), the
// controls scrolled when it leaves them. False when nothing moved, so the scene's navigation decides.
bool OnNavigate(Element* list, ListState& state, uiXuiControlNavigate_s* data) {
  const auto found = std::find(state.controls.begin(), state.controls.end(), data->control);
  if (found == state.controls.end()) {
    return false;
  }
  const int32_t index = static_cast<int32_t>(found - state.controls.begin());
  const bool horizontal = IsHorizontalLayout(state.layout);
  const uint32_t back = horizontal ? kNavigateLeft : kNavigateUp;
  const uint32_t on = horizontal ? kNavigateRight : kNavigateDown;
  uint32_t sideBack = 0xFFFFFFFFu;
  uint32_t sideOn = 0xFFFFFFFFu;
  if (state.layout == ListLayout::kRowsGrid) {
    sideBack = kNavigateLeft;
    sideOn = kNavigateRight;
  } else if (state.layout == ListLayout::kColumnsGrid) {
    sideBack = kNavigateUp;
    sideOn = kNavigateDown;
  }
  const int32_t perLine = std::max(PerLine(state), 1);
  const int32_t top = state.top;
  const int32_t selection = state.curSel;
  bool moved = false;
  const uint32_t direction = data->direction;
  if (direction == back) {
    if (index < perLine) {
      if (top > 0) {
        const int32_t target = selection - perLine;
        SetCurSel(list, target);
        if (target == state.curSel && top == state.top) {
          SetTopItem(list, top - perLine);
        }
        moved = true;
      }
    } else {
      SetCurSel(list, selection - perLine);
    }
  } else if (direction == on) {
    const int32_t lastLine = (std::max(CountVisible(state), 1) - 1) / perLine * perLine;
    if (index >= lastLine) {
      if (selection - selection % perLine + perLine < state.count) {
        const int32_t target = std::min(selection + perLine, state.count - 1);
        SetCurSel(list, target);
        if (target == state.curSel && top == state.top) {
          SetTopItem(list, top + perLine);
        }
        moved = true;
      }
    } else {
      SetCurSel(list, selection + perLine);
    }
  } else if (direction == sideBack) {
    if (index % perLine != 0) {
      SetCurSel(list, selection - 1);
    }
  } else if (direction == sideOn) {
    if (index % perLine < perLine - 1 && selection < state.count) {
      SetCurSel(list, selection + 1);
    }
  }
  if (state.focusIndex == index && !moved) {
    return false;
  }
  data->refused = 1;
  return true;
}

// The list's page keys (the shoulders): the selection to the first or last control shown, or a page further when it is
// there already.
void OnPageKey(Element* list, ListState& state, bool down) {
  const int32_t visible = CountVisible(state);
  if (state.top < 0 || state.curSel < 0 || visible == 0) {
    return;
  }
  const int32_t first = state.top;
  const int32_t last = state.top + visible - 1;
  if (!down) {
    if (state.curSel != first) {
      SetCurSel(list, first);
    } else if (state.top > 0) {
      SetTopItem(list, std::max(state.top - visible, 0));
      SetCurSel(list, state.top);
    }
    return;
  }
  if (state.curSel != last) {
    SetCurSel(list, last);
  } else if (!LastItemVisible(state)) {
    SetTopItem(list, std::min(state.top + visible, TopLimit(state)));
    SetCurSel(list, std::min(state.top + CountVisible(state) - 1, state.count - 1));
  }
}

// The list resized (LayoutListPartsOnResize, 826C62F8): as many controls as fit now, every control placed again.
void OnSize(Element* list, ListState& state) {
  if (!state.generated || state.controls.empty()) {
    return;
  }
  Element* container = ContainerOf(list, state);
  const int32_t before = ControlCount(state);
  CountControls(state, container);
  const int32_t wanted = state.rows * state.columns;
  if (wanted != before) {
    const uiXuiPackageNode_s* visualNode = FindVisual(list->visualName);
    const uiXuiPackageNode_s* itemTemplate = visualNode != nullptr ? FindTemplate(*visualNode) : nullptr;
    while (ControlCount(state) > wanted) {
      Destroy(ElementOf(state.controls.back()));
      state.controls.pop_back();
    }
    while (itemTemplate != nullptr && ControlCount(state) < wanted && AddControl(list, state, *itemTemplate, ControlCount(state))) {
    }
    if (state.focusIndex >= ControlCount(state)) {
      state.focusIndex = -1;
    }
  }
  for (int32_t index = 0; index < ControlCount(state); ++index) {
    if (Element* control = ElementOf(state.controls[static_cast<size_t>(index)])) {
      PlaceControl(control, state, index, container);
    }
  }
  Refresh(list, state);
}

}  // namespace

// XuiContainerBubbleSelChanged (826D49F0): XM_NOTIFY, the selection changed from `old` to `item`, bubbled from the list
// or scene whose selection it is.
void BubbleSelChanged(Element* container, int32_t item, int32_t old) {
  uiXuiNotifySelChanged_s change{item, old};
  uiXuiNotify_s notify{};
  notify.action = kXuiNotifySelChanged;
  notify.source = container->Outer();
  notify.extra = &change;
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, kXmNotify);
  msg.data = &notify;
  msg.dataSize = sizeof(notify);
  Bubble(container, &msg);
}

// Xui::XuiListElement::ObjectProc (826C8300): the messages XUI's list answers for the game's list classes, which see
// them first.
bool ListMessage(Element* list, uiXuiMessage_s* msg) {
  ListState& state = StateOf(list);
  int32_t* words = static_cast<int32_t*>(msg->data.get());
  switch (msg->id) {
    case kXmRender:
    case kXmPreRender:
      EnsureParts(list, state);
      return false;
    case kXmSkinChanged:
      GenerateParts(list, state);
      return false;
    case kXmDestroy:
      DestroyParts(list, state, true);
      return false;
    case kXmSize:
      msg->handled = 1;
      OnSize(list, state);
      return true;
    case kXmInsertItems:
    case kXmDeleteItems:
      msg->handled = 1;
      EnsureParts(list, state);
      Refresh(list, state);
      return true;
    case kXmGetCurSel: {
      msg->handled = 1;
      words[0] = state.curSel;
      words[1] = state.focusIndex >= 0 && state.focusIndex < ControlCount(state) ? static_cast<int32_t>(state.controls[static_cast<size_t>(state.focusIndex)]) : 0;
      return true;
    }
    case kXmSetCurSel:
      msg->handled = 1;
      OnSetCurSel(list, state, words);
      return true;
    case kXmGetTopItem:
      msg->handled = 1;
      words[0] = state.top;
      return true;
    case kXmSetTopItem:
      msg->handled = 1;
      OnSetTopItem(list, state, words);
      return true;
    case kXmGetItemCountAll: {
      int32_t answer = 0;
      switch (words[0]) {
        case kCountVisible:
          answer = CountVisible(state);
          break;
        case kCountControls:
          answer = ControlCount(state);
          break;
        case kCountAcross:
          answer = IsHorizontalLayout(state.layout) ? state.columns : state.rows;
          break;
        case kCountDown:
          answer = IsHorizontalLayout(state.layout) ? state.rows : state.columns;
          break;
        default:
          return false;
      }
      msg->handled = 1;
      words[1] = answer;
      return true;
    }
    case kXmGetItemEnableId:
      msg->handled = 1;
      words[1] = 1;
      return true;
    case kXmSetItemEnableId: {
      msg->handled = 1;
      const int32_t index = words[0] - state.top;
      if (state.count > 0 && index >= 0 && index < CountVisible(state)) {
        if (Element* control = ElementOf(state.controls[static_cast<size_t>(index)])) {
          SetControlEnabled(control, words[1] != 0);
        }
      }
      return true;
    }
    case kXmSetItemCheck: {
      msg->handled = 1;
      const int32_t index = words[0] - state.top;
      if (state.checkable && state.count > 0 && index >= 0 && index < CountVisible(state)) {
        if (Element* control = ElementOf(state.controls[static_cast<size_t>(index)])) {
          SetControlChecked(control, words[1] != 0);
        }
      }
      return true;
    }
    case kXmSetEnablestate: {
      // The list enabled or disabled: each control shown follows it and its item's own enable state. The control below
      // keeps the list's own state.
      for (int32_t index = 0; index < ControlCount(state); ++index) {
        Element* control = ElementOf(state.controls[static_cast<size_t>(index)]);
        const int32_t item = state.top + index;
        if (control != nullptr && item < state.count) {
          SetControlEnabled(control, words[0] != 0 && ItemEnabled(list, item));
        }
      }
      return false;
    }
    case kXmSetFocus: {
      msg->handled = 1;
      const uiXuiHandle other = static_cast<uiXuiHandle>(words[0]);
      if (state.focusIndex >= 0 && state.focusIndex < ControlCount(state) && !state.focusMoving) {
        if (Element* control = ElementOf(state.controls[static_cast<size_t>(state.focusIndex)])) {
          SetUserFocus(control, FocusUserOf(list));
        }
        if (state.scrollDown != 0) {
          SetScrollEndState(state.scrollDown, LastItemVisible(state) ? 0 : 1);
        }
      }
      state.focusMoving = false;
      Element* from = ElementOf(other);
      if (from == nullptr || !IsDescendant(list, from)) {
        PlayControlVisual(list, ControlVisualCause::kFocusGained);
      }
      return true;
    }
    case kXmKillFocus: {
      // The focus going to one of the list's items stays the list's: its visual keeps showing the focus.
      Element* to = ElementOf(static_cast<uiXuiHandle>(words[0]));
      if (to != nullptr && IsDescendant(list, to)) {
        msg->handled = 1;
        return true;
      }
      return false;
    }
    case kXmKeyDown: {
      const KeyClass key = ClassifyKey(*static_cast<const KeyData*>(msg->data.get()));
      if (key != KeyClass::kPageUp && key != KeyClass::kPageDown) {
        return false;
      }
      msg->handled = 1;
      OnPageKey(list, state, key == KeyClass::kPageDown);
      return true;
    }
    case kXmControlNavigate: {
      auto* data = static_cast<uiXuiControlNavigate_s*>(msg->data.get());
      if (ElementOf(data->control) == list) {
        return false;
      }
      if (OnNavigate(list, state, data)) {
        msg->handled = 1;
        return true;
      }
      return false;
    }
    default:
      return false;
  }
}

// Xui::XuiListItemElement::ObjectProc (826C4CE8): an item control asks its list's class for its item's text and image
// (the presenter's DataAssociation as the data, the item as XM_GET_SOURCE_TEXT's item), hands its navigation to its
// list and shows its state.
bool ListItemMessage(Element* item, uiXuiMessage_s* msg) {
  switch (msg->id) {
    case kXmGetSourceText:
    case kXmGetSourceImage: {
      auto* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
      Element* list = ParentList(item);
      if (data->item != 0 || list == nullptr || item->itemAssociation == -1) {
        return false;
      }
      uiXuiSourceData_s asked{};
      asked.item = item->itemAssociation;
      asked.index = data->index;
      asked.unknown_08 = 1;  // bItemData
      asked.value = -1.0f;
      uiXuiMessage_s forward{};
      uiXuiMessageInit(&forward, msg->id);
      forward.data = &asked;
      forward.dataSize = sizeof(asked);
      Send(list, &forward);
      msg->handled = forward.handled;
      data->text = asked.text;
      if (msg->id == kXmGetSourceText) {
        data->value = asked.value;
      } else {
        data->image = asked.image;
        data->cells = asked.cells;
      }
      return msg->handled != 0;
    }
    case kXmControlNavigate: {
      auto* data = static_cast<uiXuiControlNavigate_s*>(msg->data.get());
      Element* list = ParentList(item);
      if (ElementOf(data->control) != item || list == nullptr) {
        return false;
      }
      Send(list, msg);
      return msg->handled != 0;
    }
    case kXmPlayVisual:
      msg->handled = 1;
      PlayControlVisual(item, ControlVisualCause::kRefresh);
      return true;
    default:
      return false;
  }
}

// XuiScrollEnd's object procedure (826AE6B8, XuiScrollEndElement::PlayVisual 826C5040): its state set and shown: 0 the
// control's own visual state, 1 ScrollMore (ScrollMoreDisable while disabled), 2 Scrolling.
bool ScrollEndMessage(Element* scrollEnd, uiXuiMessage_s* msg) {
  if (msg->id != kXmSetScrollEndState && msg->id != kXmPlayVisual) {
    return false;
  }
  msg->handled = 1;
  if (msg->id == kXmSetScrollEndState) {
    const uint32_t state = *static_cast<const uint32_t*>(msg->data.get());
    if (state != 2 && scrollEnd->scrollEndState == state) {
      return true;
    }
    scrollEnd->scrollEndState = state;
  }
  switch (scrollEnd->scrollEndState) {
    case 0:
      PlayControlVisual(scrollEnd, ControlVisualCause::kRefresh);
      break;
    case 1:
      PlayVisualState(scrollEnd, scrollEnd->enabled ? ControlVisualState::kScrollMore : ControlVisualState::kScrollMoreDisable);
      break;
    default:
      if (scrollEnd->enabled) {
        PlayVisualState(scrollEnd, ControlVisualState::kScrolling);
      }
      break;
  }
  return true;
}

// XuiControlElement::ObjectProc's (826C0AB8) part for lists and the pad: XM_GET_ITEMCONTROL finds the child control
// showing an item; the pad's directions become XM_CONTROL_NAVIGATE for a control (not a scene) that has the focus or a
// child holding it, which (when nobody under the control takes it) the control's parent and then its own navigation
// (its NavUp, NavDown, NavLeft or NavRight, XuiControlGetNavigation) answer; the focus moves to the target unless the
// navigation was refused.
bool ControlListMessage(Element* control, uiXuiMessage_s* msg) {
  switch (msg->id) {
    case kXmGetItemControl: {
      int32_t* data = static_cast<int32_t*>(msg->data.get());
      msg->handled = 1;
      data[1] = 0;
      for (const Element* child : control->children) {
        if (ElementIsA(child, BuiltIn(BuiltInKind::kControl)) && child->itemAssociation == data[0]) {
          data[1] = static_cast<int32_t>(child->Outer());
          break;
        }
      }
      return true;
    }
    case kXmKeyDown: {
      if (control->scene != nullptr || uiXuiElementTreeHasFocus(control->Outer()) == 0) {
        return false;
      }
      const KeyClass key = ClassifyKey(*static_cast<const KeyData*>(msg->data.get()));
      uint32_t direction = 0;
      switch (key) {
        case KeyClass::kUp:
          direction = kNavigateUp;
          break;
        case KeyClass::kDown:
          direction = kNavigateDown;
          break;
        case KeyClass::kLeft:
          direction = kNavigateLeft;
          break;
        case KeyClass::kRight:
          direction = kNavigateRight;
          break;
        default:
          return false;
      }
      uiXuiControlNavigate_s navigate{};
      navigate.direction = direction;
      navigate.control = control->Outer();
      uiXuiMessage_s ask{};
      uiXuiMessageInit(&ask, kXmControlNavigate);
      ask.data = &navigate;
      ask.dataSize = sizeof(navigate);
      Send(control, &ask);
      if (ask.handled == 0) {
        return false;
      }
      msg->handled = 1;
      if (navigate.refused == 0) {
        if (Element* target = ElementOf(navigate.target)) {
          Element* focus = TreeFocus(control);
          SetUserFocus(target, FocusUserOf(focus));
        }
      }
      return true;
    }
    case kXmControlNavigate: {
      auto* navigate = static_cast<uiXuiControlNavigate_s*>(msg->data.get());
      if (ElementOf(navigate->control) != control) {
        return false;
      }
      if (control->parent != nullptr) {
        Send(control->parent, msg);
        if (msg->handled != 0) {
          return true;
        }
      }
      const uiXuiHandle target = uiXuiControlGetNavigation(control->Outer(), navigate->direction, 0, 1);
      navigate->target = target;
      if (target == 0) {
        return false;
      }
      msg->handled = 1;
      if (target == control->Outer()) {
        navigate->refused = 1;
      }
      return true;
    }
    default:
      return false;
  }
}

void ListVisualChanged(Element* list) {
  ListState& state = StateOf(list);
  if (state.generated) {
    GenerateParts(list, state);
  }
}

// XuiListItemElement::PlayVisual (826C4A60): an item control without the focus that shows the list's selection plays
// NormalSel (with Check and Disable as it is); any other state is the control's own.
bool ListItemPlayVisual(Element* item, ControlVisualCause cause) {
  Element* list = ParentList(item);
  if (list == nullptr) {
    return false;
  }
  const bool focused = cause == ControlVisualCause::kRefresh ? uiXuiElementTreeHasFocus(item->Outer()) != 0 : cause == ControlVisualCause::kFocusGained;
  if (focused) {
    return false;
  }
  uiXuiHandle selected = 0;
  uiXuiListGetCurSel(list->Outer(), &selected);
  if (selected != item->Outer()) {
    return false;
  }
  ControlVisualState state = item->checked ? ControlVisualState::kNormalSelCheck : ControlVisualState::kNormalSel;
  if (!item->enabled) {
    state = item->checked ? ControlVisualState::kNormalSelCheckDisable : ControlVisualState::kNormalSelDisable;
  }
  PlayVisualState(item, state);
  return true;
}

}  // namespace detip::native::ui::runtime

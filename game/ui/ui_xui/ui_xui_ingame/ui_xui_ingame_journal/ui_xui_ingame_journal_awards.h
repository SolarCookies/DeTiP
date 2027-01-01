#pragma once

// ui_xui_ingame_journal_awards, native: the journal's award pages (JournalAwards and its animal, plant and tool pages,
// scenes 55 to 57), the award list's object getter and the list item count helper (stage 1
// ui_xui_ingame_journal_awards.cpp), and what the journal's list pages share (stage 1 ui_xui_support_xui2_g1.h and
// ui_xui_support_xui2_g2.h, the parts the compiler inlines into every page): the page view count, the cursor over a
// page's lists, the selection callback's walk to the page and the back and forward buttons of the two list pages.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboardmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_pages_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// JournalAwards (scenes 55 to 57, 516 bytes): one or two award lists of six awards under the journal page it was
// opened for. Its three kinds share its vtable but for OnInit.
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kJournalAwardsLists = 2;
inline constexpr uint32_t kJournalAwardsPerList = 6;

struct JournalAwards_s {
  uiXuiScenePinata_s base;                  // +0x000
  uiXuiHandle lists[kJournalAwardsLists];   // +0x1D8 list_Entries (and list_Entries2), AwardLists
  int32_t listCount;                        // +0x1E0
  int32_t currentList;                      // +0x1E4 the list with the focus
  uiXuiHandle backButton;                   // +0x1E8 backButton
  uiXuiHandle forwardButton;                // +0x1EC forwardButton
  uiXuiHandle cursorButton;                 // +0x1F0 button_Cursor
  Ptr<JournalPage_s> page;                  // +0x1F4
  int32_t focused;                          // +0x1F8 the page's focus as last seen
  Ptr<JournalCursor_s> cursor;              // +0x1FC
  int32_t leaving;                          // +0x200 a back, close or link action left the page
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalAwards_s) == 516 && offsetof(JournalAwards_s, page) == 500 && offsetof(JournalAwards_s, cursor) == 508);
#endif

// ui_xui_ingame_journal_awards.cpp: AwardList's getter, the award pages and the list item count helper.
const JournalPageFuncs_s* JournalAwardsGetFuncs(int32_t kind);  // native only
uiAwardList_s* AwardList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalAwards__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalAwardsAnimal__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalAwardsPlant__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalAwardsTool__CreateInstance(uiXuiHandle object, void** out);
JournalAwards_s* JournalAwards__JournalAwards(JournalAwards_s* self, int32_t scene);
uint32_t JournalAwards__OnInit(JournalAwards_s* self, const JournalPageInit_s* init);
void JournalAwards__OnOpenShow(JournalAwards_s* self);
void JournalAwards__OnDestroy(JournalAwards_s* self);
void JournalAwards__OnTick(JournalAwards_s* self, float seconds);
uint32_t JournalAwards__OnPressing(JournalAwards_s* self, uiXuiHandle control, uint32_t key);
void JournalAwards___MeUpdateBackForwardButtons(JournalAwards_s* self, uint32_t show);
void JournalAwards__SetCursorStuff(JournalAwards_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalAwards_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
uint32_t JournalAwards__OnNotifySelChanged(JournalAwards_s* self, uiXuiHandle source, uint32_t a, uint32_t* handled);
void JournalAwards__GameMessageHandler(JournalAwards_s* self, obj::objMsg_s* msg);
uint32_t JournalAwardsAnimal__OnInit(JournalAwards_s* self, const JournalPageInit_s* init);
uint32_t JournalAwardsPlant__OnInit(JournalAwards_s* self, const JournalPageInit_s* init);
uint32_t JournalAwardsTool__OnInit(JournalAwards_s* self, const JournalPageInit_s* init);
void uiXuiIngameJournalAwardsRegisterClasses();
int32_t CXuiList__GetItemCount(uiXuiHandle list);
void CXuiList__XuiMessageGetItemCount(uiXuiMessage_s* msg, int32_t* data, uint32_t a);

// ---------------------------------------------------------------------------------------------------------------------
// What the journal's list pages share. Native only.
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr float kJournalCursorLit = 1.0f;      // 0x8215C734
inline constexpr float kJournalCursorDimmed = 0.65f;  // 0x82161190
inline constexpr float kJournalCursorScale = 1.15f;   // 0x82161978

// The shoulder keys (VK_PAD_LSHOULDER, VK_PAD_RSHOULDER) the pages leave to the journal.
inline constexpr uint32_t kJournalKeyShoulderFirst = 22560;
inline constexpr uint32_t kJournalKeyShoulderLast = 22561;

// The journal's open for tag page and the actions the pages answer.
inline constexpr uint32_t kJournalOpenTagPage = 22;
inline constexpr uint32_t kJournalActionNone = 220;
inline constexpr uint32_t kJournalActionAccept = 80;
inline constexpr uint32_t kJournalActionBack = 81;
inline constexpr uint32_t kJournalActionClose = 82;
inline constexpr uint32_t kJournalActionAltBack = 117;
inline constexpr uint32_t kJournalAbilityClose = 194;

// The game messages the pages take: an action started (294), an action (295), the journal's previous page (687) and
// next page (688).
inline constexpr uint32_t kJournalMsgActionStarted = 294;
inline constexpr uint32_t kJournalMsgAction = 295;
inline constexpr uint32_t kJournalMsgPrevPage = 687;
inline constexpr uint32_t kJournalMsgNextPage = 688;

// The ui state words a page counts itself in when it is viewed (the journal pages' own and the shared one).
inline constexpr uint32_t kJournalStatePages = 128;
inline constexpr uint32_t kJournalStateShared = 244;

// The page a scene is, for the slots of its vtable: every page starts with its scene.
template <typename T>
T* JournalSceneOf(uiXuiScene_s* scene) {
  return reinterpret_cast<T*>(scene);
}

// The action of an action message (295, 294): its id, kJournalActionNone without one.
inline uint32_t JournalActionOf(const obj::objMsg_s* msg) {
  const auto* action = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
  return action->action != nullptr ? action->action->action : kJournalActionNone;
}

// The action message answered (its +12).
inline void JournalAnswerAction(obj::objMsg_s* msg, uint32_t answer) {
  reinterpret_cast<support::supportPinataMsgAction_s*>(msg)->answer = answer;
}

// A page viewed (or opened): its count and the shared count of the current ui state raised, for states 0 and 1 only.
inline void JournalCountPageView() {
  for (const uint32_t offset : {kJournalStatePages, kJournalStateShared}) {
    if (int32_t* count = uiStateGetCounter(offset); count != nullptr) {
      ++*count;
    }
  }
}

// A page gone: the same counts lowered, neither below 0.
inline void JournalUncountPage() {
  for (const uint32_t offset : {kJournalStatePages, kJournalStateShared}) {
    if (int32_t* count = uiStateGetCounter(offset); count != nullptr && *count > 0) {
      --*count;
    }
  }
}

// What every X::GetObjectFromHandle inlines: the class and its base class looked up by name once (the answers the
// original keeps in statics; natively each class is looked up again by the UI), then the object of the handle; null
// when it has none.
template <typename T>
T* JournalObjectOfClass(uiXuiHandle handle, bool& lookedUp, const char16_t* name, const char16_t* baseName) {
  if (!lookedUp) {
    uiXuiFindClass(name);
    uiXuiFindClass(baseName);
    lookedUp = true;
  }
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<T*>(object);
}

// One list class of a journal page's RegisterClasses: an XUIClass over XuiList with the object procedure every game
// class has, its CreateInstance and the DestroyInstance every journal list registers with, registered with the UI. The
// original then looks the class and XuiList up by name into the statics its getter reads; natively each getter looks
// its class up itself, so the lookups are made and their answers dropped.
inline void JournalRegisterListClass(const char16_t* name, uiXuiCreateInstanceFunc create) {
  uiXuiClassInfo_s info = {};
  info.name = name;
  info.baseName = u"XuiList";
  info.objectProc = CXuiElementImplBase___ObjectProc;
  info.createInstance = create;
  info.destroyInstance = JournalVillageGossipList__DestroyInstance;
  uiXuiClass_s* handle = nullptr;
  uiXuiRegisterClass(&info, &handle);
  uiXuiFindClass(name);
  uiXuiFindClass(u"XuiList");
}

// A new JournalCursor (operator new, then its constructor) over the control, null when out of memory.
inline JournalCursor_s* JournalNewCursor(uiXuiHandle control, void* data) {
  void* memory = libcmt::operator_new(static_cast<uint32_t>(sizeof(JournalCursor_s)));
  return memory != nullptr ? JournalCursor__JournalCursor(static_cast<JournalCursor_s*>(memory), control, data) : nullptr;
}

// A page's cursor lit (fully opaque) or not (dimmed). The original stores through the cursor without testing it.
inline void JournalLightCursor(JournalCursor_s* cursor, int32_t lit) {
  cursor->lit = static_cast<uint32_t>(lit);
  cursor->wantedOpacity = lit != 0 ? kJournalCursorLit : kJournalCursorDimmed;
}

// The hyper list unit of a list's selected item, null when nothing shown is selected.
inline uiXuiHyperListUnit_s* JournalSelectedUnit(uiXuiHyperList_s* list) {
  uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&list->list);
  return item != nullptr ? uiXuiListItemGetHyperUnit(item) : nullptr;
}

// Whether a unit's selected link is shown and leads somewhere.
inline bool JournalUnitIsLive(const uiXuiHyperListUnit_s* unit) {
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  return link.shown != 0 && link.kind != 0;
}

// The journal's previous and next page buttons, each enabled and shown or not.
inline void JournalShowPageButtons(JournalPage_s* page, uint32_t previous, uint32_t next) {
  JournalNavigation_s* navigation = page->navigation;
  uiXuiControlSetEnable(navigation->prevButton, previous);
  uiXuiElementSetShow(navigation->prevButton, previous);
  navigation = page->navigation;
  uiXuiControlSetEnable(navigation->nextButton, next);
  uiXuiElementSetShow(navigation->nextButton, next);
}

// The X::SetCursorStuff of the journal list pages: the page's cursor (when it has one) sent to the selected link's
// data (its control) at the position, size and rotation with a 1.15 scale, lit while the link is live and the page has
// focus; the link ability (80) by the same test. The pages differ in where they keep the cursor and focus.
inline void JournalListPageSetCursor(uiXuiScenePinata_s* page, JournalCursor_s* cursor, int32_t focused, const uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const bool live = JournalUnitIsLive(unit);
  const uint32_t lit = live && focused != 0 ? 1u : 0u;
  if (cursor != nullptr) {
    const uiXuiHyperListLink_s& link = unit->links[unit->selected];
    JournalCursor__SetWanted(cursor, 0, static_cast<uint32_t>(link.data), position, width, height, rotation, kJournalCursorScale, lit, 0, 1);
  }
  XuiClass_Scene_Pinata__ModifyAbility(page, kJournalActionAccept, lit);
}

// The X_meSelectionChangeCallback of the journal list pages: the page the list sits on (its class looked up once) moves
// its cursor. The original leaves the page as its frame held it when the parent is not an object; natively it is null.
template <typename Page, typename SetCursor>
void JournalListPageSelectionChanged(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation, bool& lookedUp, const char16_t* name, SetCursor setCursor) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  Page* page = JournalObjectOfClass<Page>(parent, lookedUp, name, u"XuiScene");
  setCursor(page, item, unit, position, width, height, rotation);
}

// The focus entry on top of the xui system's focus stack (a list of words), -1 when the stack is empty.
inline uint32_t JournalFocusStackTop(const uiXuiScene_s* scene) {
  const ds::dsList_s* stack = scene->system->focusManager->focusStack;
  if (stack->top.get() == stack->base.get()) {
    return 0xFFFFFFFFu;
  }
  return *reinterpret_cast<const uint32_t*>(stack->top.get() - stack->blockSize);
}

// The buttons of the two list pages (residents, player log) over `total` entries, seven to a list: hidden, every button
// and the journal's page buttons off; shown, the journal's previous page while entries come before the page, back while
// there is a page or a list to go back to, the next page while more than 14 entries follow, forward while there is one
// more list.
struct JournalTwoListButtons_s {
  uiXuiHandle back;
  uiXuiHandle forward;
  JournalPage_s* page;
  int32_t focused;
  uint32_t currentList;
};

template <typename Total>
void JournalTwoListUpdateBackForwardButtons(const JournalTwoListButtons_s& buttons, uint32_t show, Total total) {
  if (show == 0 || buttons.focused == 0) {
    uiXuiControlSetEnable(buttons.back, 0);
    uiXuiControlSetEnable(buttons.forward, 0);
    JournalShowPageButtons(buttons.page, 0, 0);
    return;
  }
  JournalPage_s* page = buttons.page;
  const uint32_t count = total();
  const uint32_t previous = page->top > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->prevButton, previous);
  uiXuiElementSetShow(page->navigation->prevButton, previous);
  uiXuiControlSetEnable(buttons.back, (previous != 0 || buttons.currentList == 1) ? 1u : 0u);
  const uint32_t next = static_cast<int32_t>(count - static_cast<uint32_t>(page->top) - 14u) > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->nextButton, next);
  uiXuiElementSetShow(page->navigation->nextButton, next);
  int32_t more = 0;
  if (buttons.currentList == 0) {
    more = static_cast<int32_t>(count - static_cast<uint32_t>(page->top) - 7u);
  }
  uiXuiControlSetEnable(buttons.forward, (next != 0 || more > 0) ? 1u : 0u);
}

}  // namespace detip::native::ui

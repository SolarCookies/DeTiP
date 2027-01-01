// ui_xui_ingame_journal_contents, native: the journal's contents pages (JournalContents, scene 48), two lists of seven
// entries side by side with back and forward buttons and the journal cursor. The entries of a section are the usable
// tags of its tag classes the player has seen, sorted by name, with the section's how to pages in front; an entry opens
// its tag's journal page or its how to page.

#include <algorithm>
#include <cstring>
#include <initializer_list>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_computerrecords.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_contents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_residents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneContents = 48;
constexpr uint32_t kEntriesPerList = 7;
constexpr uint32_t kEntryGrow = 7;

constexpr uint32_t kSectionHowToOnly = 14;  // the how to section: every how to page the player has seen
constexpr int32_t kNoTagClass = 46;         // an unused class of a section, and the class of the single tag 0
constexpr uint32_t kTagClasses = 5;
constexpr uint32_t kHowTos = 2;
constexpr uint32_t kHowToPages = 39;        // the how to pages 1 to 38
constexpr int32_t kTagClassKeepsOut = 26;   // supportPinataTagClassify's class of tags the contents leave out

// The player queries: message 653 (has the player seen tag `key` (stat 21), answered in value) and message 646 (has the
// player seen stat 4579 + page, answered in value).
constexpr uint32_t kMsgSeenTag = 653;
constexpr uint32_t kSeenTagStat = 21;
constexpr uint32_t kMsgSeenStat = 646;
constexpr uint32_t kHowToStatBase = 4579;

// The couch only how to pages, left out while the couch player has the ui.
constexpr uint32_t kCouchHowTos[] = {6, 28, 32};

constexpr const char16_t* kIdList1 = u"list_Entries1";           // 0x821536C4
constexpr const char16_t* kIdList2 = u"list_Entries2";           // 0x82153B00
constexpr const char16_t* kIdCursor = u"button_Cursor";          // 0x8214BEA4
constexpr const char16_t* kIdBack = u"backButton";               // 0x82153520
constexpr const char16_t* kIdForward = u"forwardButton";         // 0x82153538
constexpr const char16_t* kIdBackDpad = u"backButtonDpad";       // 0x82153B1C
constexpr const char16_t* kIdForwardDpad = u"forwardButtonDpad"; // 0x82153B3C
constexpr const char16_t* kEntryVisual = u"NEW_journal_reqs_entry";  // 0x8214B564
constexpr uint32_t kEntryVisualChars = 32;
constexpr const char* kLocHowTo = "howto";        // 0x82154408
constexpr const char* kLocContents = "contents";  // 0x8212DFF0

// The section list (0x83DC3628, a dsList2_s of JournalContentsEntry_s) and how many pages use it (0x83DC363C).
ds::dsList2_s gSections = {};
uint32_t gSectionUsers = 0;

// The class lookups the getters and the selection callback make once.
bool gListLookedUp = false;
bool gContentsLookedUp = false;

JournalContentsList_s* ListOf(const JournalContents_s* self, uint32_t side) {
  return JournalContentsList__GetObjectFromHandle(self->lists[side]);
}

// The entry at `index` of the section list.
JournalContentsEntry_s* SectionEntry(const ds::dsList2_s* entries, uint32_t index) {
  return reinterpret_cast<JournalContentsEntry_s*>(entries->base.get() + index * entries->blockSize);
}

// Whether the player has seen tag `tag` (message 653).
bool PlayerSawTag(player::playerInst_s* player, int32_t tag) {
  player::playerMsgAutoStat_s msg;
  obj::objMsgInit(&msg.header, kMsgSeenTag);
  msg.tag = tag;
  msg.stat = kSeenTagStat;
  msg.value = 0;
  player::playerInstSendMessage(player, &msg);
  return msg.value != 0;
}

// Whether the player has seen how to page `page` (message 646 for stat 4579 + page).
bool PlayerSawHowTo(player::playerInst_s* player, uint32_t page) {
  player::playerMsgStat_s msg;
  obj::objMsgInit(&msg.header, kMsgSeenStat);
  msg.stat = kHowToStatBase + page;
  msg.value = 0;
  player::playerInstSendMessage(player, &msg);
  return msg.value != 0;
}

// A how to entry: its kind, page and no icon, and its name from the page's loc text (a buffer of `nameChars`).
void FillHowToEntry(JournalContentsEntry_s* entry, uint32_t page, uint32_t nameChars) {
  entry->kind = kContentsEntryHowTo;
  entry->tag = static_cast<int32_t>(page);
  std::memset(entry->icon, 0, sizeof(entry->icon));
  const char* aid = reinterpret_cast<const char*>(uiJournalGetHowToPages() + page * kHowToPageSize);
  const char16_t* text = uiLocTextGetText(aid, kLocHowTo, kLocContents);
  libcmt::wcsncpy_s(entry->name, nameChars, text, nameChars - 1);
}

// The section list's inlined insert at the front: grown by its grow size when full, the entries moved up a block.
// Returns the new first entry.
JournalContentsEntry_s* InsertAtFront(ds::dsList2_s* list) {
  const uint32_t count = list->listSize;
  uint8_t* entry = list->top.get();
  uint8_t* base;
  if (entry == list->max.get()) {
    uint8_t* const oldBase = list->base.get();
    const uint32_t used = static_cast<uint32_t>(entry - oldBase);
    const uint32_t size = static_cast<uint32_t>(list->allocSize) * list->blockSize + used;
    base = static_cast<uint8_t*>(oldBase != nullptr ? gl::glMemRealloc(oldBase, size) : gl::glMemAlloc(size));
    list->base = base;
    list->max = base + size;
    entry = base + used;
  } else {
    base = list->base.get();
  }
  const uint32_t blockSize = list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  uint8_t* const end = entry + blockSize;
  list->top = end;
  if (count != 0) {
    std::memmove(base + blockSize, base, static_cast<size_t>(end - blockSize - base));
    entry = base;
  }
  return reinterpret_cast<JournalContentsEntry_s*>(entry);
}

// The page's selection change slot (vtable +156) called on its focused list with nothing handled yet.
void NotifySide(JournalContents_s* self) {
  uint32_t handled = 0;
  const auto* funcs = reinterpret_cast<const JournalPageFuncs_s*>(self->base.scene.vtable.get());
  funcs->onNotifySelChanged(&self->base.scene, self->lists[self->side], 0, &handled);
}

}  // namespace

// JournalContents's vtable (vtbl_JournalContents 0x82153CA8). Its open slot is JournalComputerRecords::OnOpenShow and
// its navigate slot JournalComputerRecords::_MeEntryIfAny, the computer records page's (the same code serves both).
const JournalPageFuncs_s* JournalContentsGetFuncs() {
  static const JournalPageFuncs_s* const table = [] {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return JournalContents__OnInit(JournalSceneOf<JournalContents_s>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalContents__OnDestroy(JournalSceneOf<JournalContents_s>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { JournalContents__OnTick(JournalSceneOf<JournalContents_s>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { JournalComputerRecords__OnOpenShow(JournalSceneOf<JournalComputerRecords_s>(scene)); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return JournalContents__OnPressing(JournalSceneOf<JournalContents_s>(scene), object, key); };
    funcs->scene.onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle target, [[maybe_unused]] uiXuiHandle control) { return JournalComputerRecords__MeEntryIfAny(JournalSceneOf<JournalComputerRecords_s>(scene), target); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalContents__GameMessageHandler(JournalSceneOf<JournalContents_s>(scene), msg); };
    funcs->onNotifySelChanged = +[](uiXuiScene_s* scene, uiXuiHandle source, uint32_t a, uint32_t* handled) { return JournalContents__OnNotifySelChanged(JournalSceneOf<JournalContents_s>(scene), source, a, handled); };
    return funcs;
  }();
  return table;
}

// JournalContentsList's vtable (vtbl_JournalContentsList 0x82153D48): the hyper list's with the journal lists' message
// map, the shared deleting destructor and item count, and its own unit filler.
const uiXuiHyperListFuncs_s* JournalContentsListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = JournalContents__ListScalarDeletingDestructor;
    funcs->list.getItemCount = AwardList__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalContentsList___MeInitHyperListUnit(static_cast<JournalContentsList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalContents::CreateInstance(hObj, out): a new contents page (scene 48), its handles, page and cursor cleared.
// S_OK, or E_OUTOFMEMORY.
int32_t JournalContents__CreateInstance(uiXuiHandle object, void** out) {
  JournalContents_s* page = NewSceneInstance<JournalContents_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&page->base, kSceneContents);
  page->base.scene.vtable = &JournalContentsGetFuncs()->scene;
  page->lists[0] = 0;
  page->lists[1] = 0;
  page->cursorButton = 0;
  page->backButton = 0;
  page->forwardButton = 0;
  page->backButtonDpad = 0;
  page->forwardButtonDpad = 0;
  page->page = nullptr;
  page->cursor = nullptr;
  page->leaving = 0;
  return BindSceneInstance(&page->base, object, out);
}
DETIP_NATIVE(sub_82607330, JournalContents__CreateInstance);

// JournalContentsList::GetObjectFromHandle(handle): the contents list of a handle.
JournalContentsList_s* JournalContentsList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<JournalContentsList_s>(handle, gListLookedUp, u"JournalContentsList", u"XuiList");
}
DETIP_NATIVE(sub_826073D0, JournalContentsList__GetObjectFromHandle);

// JournalContentsList::CreateInstance(hObj, out): a new contents list with its entry visual named and nothing to show.
// S_OK, or E_OUTOFMEMORY.
int32_t JournalContentsList__CreateInstance(uiXuiHandle object, void** out) {
  JournalContentsList_s* list = NewSceneInstance<JournalContentsList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalContentsListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kEntryVisualChars, kEntryVisual, kEntryVisualChars - 1);
  list->entries = nullptr;
  list->first = 0;
  list->count = 0;
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_82607448, JournalContentsList__CreateInstance);

// JournalContents::OnInit(this, init): the children found, the section list built, the cursor made (lit on a page with
// the focus), each list filled with up to seven entries from the page's first (the second list seven on), the buttons
// and the journal's page buttons off, and the page view counted. Returns 1.
uint32_t JournalContents__OnInit(JournalContents_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, kIdList1, &self->lists[0]);
  uiXuiElementGetChildById(handle, kIdList2, &self->lists[1]);
  uiXuiElementGetChildById(handle, kIdCursor, &self->cursorButton);
  uiXuiElementGetChildById(handle, kIdBack, &self->backButton);
  uiXuiElementGetChildById(handle, kIdForward, &self->forwardButton);
  uiXuiElementGetChildById(handle, kIdBackDpad, &self->backButtonDpad);
  uiXuiElementGetChildById(handle, kIdForwardDpad, &self->forwardButtonDpad);
  self->shownPage = self->page->focused;
  self->side = self->page->second != 0 ? 1u : 0u;
  JournalContents___MeInitAndSortSectionList(self);
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, JournalPageCursorData(self->page));
  const int32_t shown = self->shownPage;
  self->cursor = cursor;
  JournalLightCursor(cursor, shown);
  for (uint32_t side = 0; side < kJournalContentsLists; ++side) {
    const uint32_t first = static_cast<uint32_t>(self->page->top) + side * kEntriesPerList;
    JournalContentsList_s* list = ListOf(self, side);
    const ds::dsList_s* items = list->hyper.list.items;
    list->entries = &gSections;
    list->first = first;
    const int32_t shownItems = static_cast<int32_t>(items->listSize);
    if (shownItems > 0) {
      XuiListDeleteItems(list->hyper.list.handle, 0, shownItems);
    }
    list->count = static_cast<int32_t>(static_cast<uint32_t>(list->entries->listSize) - list->first);
    if (list->count > static_cast<int32_t>(kEntriesPerList)) {
      list->count = static_cast<int32_t>(kEntriesPerList);
    }
    if (list->count > 0) {
      list->hyper.list.inserting = 1;
      XuiListInsertItems(list->hyper.list.handle, 0, list->count);
      list->hyper.list.inserting = 0;
    }
    list->hyper.selectionChanged = JournalContents_meSelectionChangeCallback;
    XuiContainerSetCurSel(list->hyper.list.handle, side == 0 ? self->page->selection : self->page->secondSelection);
    list->hyper.list.locked = self->shownPage == 0 ? 1u : 0u;
  }
  for (const uiXuiHandle button : {self->backButton, self->forwardButton, self->backButtonDpad, self->forwardButtonDpad}) {
    uiXuiControlSetEnable(button, 0);
  }
  JournalShowPageButtons(self->page, 0, 0);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_826074E8, JournalContents__OnInit);

// JournalContents::OnDestroy(this): the cursor deleted, the menus' default abilities back, and the section list
// destroyed with its last user.
void JournalContents__OnDestroy(JournalContents_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
  --gSectionUsers;
  if (gSectionUsers == 0) {
    ds::dsList2Destruct(&gSections);
  }
}
DETIP_NATIVE(sub_826077D0, JournalContents__OnDestroy);

// JournalContents::OnTick(this, seconds): a change of the page's focus updates the buttons, the lists' locks and
// whether the focused entry can be accepted (the cursor lit or dimmed); then the cursor ticks.
void JournalContents__OnTick(JournalContents_s* self, float seconds) {
  const int32_t page = self->page->focused;
  if (self->shownPage != page) {
    self->shownPage = page;
    int32_t accept = page;
    JournalContents___MeUpdateBackForwardButtons(self, static_cast<uint32_t>(page));
    for (uint32_t side = 0; side < kJournalContentsLists; ++side) {
      JournalContentsList_s* list = ListOf(self, side);
      list->hyper.list.locked = self->shownPage == 0 ? 1u : 0u;
      if (side == self->side && accept != 0) {
        const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&list->hyper);
        if (unit != nullptr) {
          accept = JournalUnitIsLive(unit) ? 1 : 0;
        }
      }
    }
    JournalLightCursor(self->cursor, accept);
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalActionAccept, static_cast<uint32_t>(accept));
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_82607830, JournalContents__OnTick);

// JournalContents::OnPressing(this, control, key): with the focus, a back button moves to the left list (or turns the
// journal's page back from it) and a forward button to the right list (or turns the page on); the selection to restore
// is clamped into the new list and the page told (vtable +156). The shoulder keys are left to the journal. Returns 1
// when the lists switched or the page has no focus, 0 otherwise.
uint32_t JournalContents__OnPressing(JournalContents_s* self, uiXuiHandle control, uint32_t key) {
  if (self->shownPage == 0) {
    return 1;
  }
  if (key >= kJournalKeyShoulderFirst && key <= kJournalKeyShoulderLast) {
    return 0;
  }
  uint32_t side;
  if (control == self->backButton || control == self->backButtonDpad) {
    side = self->side;
    if (side == 0) {
      JournalNavigation__PressPrevButton(self->page->navigation);
      return 0;
    }
  } else if (control == self->forwardButton || control == self->forwardButtonDpad) {
    side = self->side;
    if (side == 1) {
      JournalNavigation__PressNextButton(self->page->navigation);
      return 0;
    }
  } else {
    return 0;
  }
  const uint32_t other = 1u - side;
  self->side = other;
  uiXuiElementSetFocus(self->lists[other], self->base.scene.user);
  JournalContents___MeUpdateBackForwardButtons(self, 1);
  if (self->selection >= 0) {
    const int32_t last = CXuiList__GetItemCount(self->lists[self->side]) - 1;
    int32_t selection = self->selection;
    if (selection < 0) {
      selection = 0;
    } else if (selection > last) {
      selection = last;
    }
    XuiContainerSetCurSel(self->lists[self->side], selection);
  }
  NotifySide(self);
  return 1;
}
DETIP_NATIVE(sub_82607940, JournalContents__OnPressing);

// JournalContents_meSelectionChangeCallback(list, a, unit, position, width, height, rotation): the contents page the
// list sits on moves its cursor through JournalAwards::SetCursorStuff, as the original calls it.
void JournalContents_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const auto setCursor = [](JournalContents_s* page, uiXuiListItem_s* which, uiXuiHyperListUnit_s* selected, const ml::mlVec2* at, float w, float h, float r) { JournalAwards__SetCursorStuff(reinterpret_cast<JournalAwards_s*>(page), which, selected, at, w, h, r); };
  JournalListPageSelectionChanged<JournalContents_s>(list, item, unit, position, width, height, rotation, gContentsLookedUp, u"JournalContents", setCursor);
}
DETIP_NATIVE(sub_82607AB8, JournalContents_meSelectionChangeCallback);

// JournalContents::_MeUpdateBackForwardButtons(this, enabled): the journal's page buttons and the back and forward
// buttons enabled as the page and the focused side allow; all off when disabled or without the focus.
void JournalContents___MeUpdateBackForwardButtons(JournalContents_s* self, uint32_t enabled) {
  if (enabled == 0 || self->shownPage == 0) {
    for (const uiXuiHandle button : {self->backButton, self->forwardButton, self->backButtonDpad, self->forwardButtonDpad}) {
      uiXuiControlSetEnable(button, 0);
    }
    JournalShowPageButtons(self->page, 0, 0);
    return;
  }
  JournalPage_s* page = self->page;
  const uint32_t sections = gSections.listSize;
  uint32_t back = page->top > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->prevButton, back);
  uiXuiElementSetShow(page->navigation->prevButton, back);
  if (back != 0 || self->side == 1) {
    back = 1;
  }
  uiXuiControlSetEnable(self->backButton, back);
  uiXuiControlSetEnable(self->backButtonDpad, back);
  page = self->page;
  uint32_t forward = static_cast<int32_t>(sections - static_cast<uint32_t>(page->top) - 14u) > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->nextButton, forward);
  uiXuiElementSetShow(page->navigation->nextButton, forward);
  const uint32_t rightRoom = self->side == 0 ? sections - static_cast<uint32_t>(self->page->top) - 7u : 0u;
  if (forward != 0 || static_cast<int32_t>(rightRoom) > 0) {
    forward = 1;
  }
  uiXuiControlSetEnable(self->forwardButton, forward);
  uiXuiControlSetEnable(self->forwardButtonDpad, forward);
}
DETIP_NATIVE(sub_82607B68, JournalContents___MeUpdateBackForwardButtons);

// JournalContents::OnNotifySelChanged(this, source, a, handled): once the scene is initialised, a selection change of
// the focused list is kept as the selection to restore, in the journal page (both selections and the focused side) and
// in the page before it when that one is of the same kind. The computer records page's slot too. Returns 0.
uint32_t JournalContents__OnNotifySelChanged(JournalContents_s* self, uiXuiHandle source, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t* handled) {
  if (self->base.scene.resultOk == 0) {
    return 0;
  }
  const uiXuiHandle list = self->lists[self->side];
  if (source != list) {
    return 0;
  }
  const int32_t selection = XuiContainerGetCurSel(list);
  if (selection == -1) {
    return 0;
  }
  self->selection = selection;
  self->page->selection = selection;
  self->page->secondSelection = self->selection;
  self->page->second = self->side != 0 ? 1 : 0;
  JournalPage_s* page = self->page;
  JournalPage_s* linked = JournalPageGetPrevious(page);
  if (linked == nullptr || static_cast<int32_t>(linked->unknown_00) != static_cast<int32_t>(page->unknown_00)) {
    return 0;
  }
  linked->selection = self->selection;
  JournalPageGetPrevious(self->page)->secondSelection = self->selection;
  return 0;
}
DETIP_NATIVE(sub_82607D08, JournalContents__OnNotifySelChanged);

// JournalContents::GameMessageHandler(this, msg): an action (295): accept opens the selected entry's tag page or how to
// page, back (81) and the other back (117) navigate back, close (82) closes the journal; an action started (294) of
// those disables both lists. 687 navigates back and 688 opens the contents at the next page. The ones handled are
// answered; the scene's handling follows.
void JournalContents__GameMessageHandler(JournalContents_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  bool handled = false;
  if (id == kJournalMsgAction) {
    const uint32_t action = JournalActionOf(msg);
    if (action == kJournalActionAccept) {
      const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&ListOf(self, self->side)->hyper);
      if (unit != nullptr) {
        const auto* entry = static_cast<const JournalContentsEntry_s*>(unit->data.pointer.get());
        if (entry->kind == kContentsEntryTag) {
          support::supportPinataMsg_Send_JournalOpenForTag(entry->tag, kJournalOpenTagPage);
        } else if (entry->kind == kContentsEntryHowTo) {
          support::supportPinataMsg_Send_JournalOpenHowTo(static_cast<uint32_t>(entry->tag));
        }
      }
      handled = true;
    } else if (action == kJournalActionBack) {
      support::supportPinataMsg_Send_JournalNavigateBack(1, 1);
      handled = true;
    } else if (action == kJournalActionClose) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalAbilityClose, 0);
      uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
      handled = true;
    } else if (action == kJournalActionAltBack) {
      support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
      handled = true;
    }
  } else if (id == kJournalMsgActionStarted) {
    const auto* started = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
    if (started->action != nullptr) {
      const int32_t action = static_cast<int32_t>(started->action->action);
      if ((action >= 80 && action <= 82) || action == 117) {
        uiXuiControlSetEnable(ListOf(self, 0)->hyper.list.handle, 0);
        uiXuiControlSetEnable(ListOf(self, 1)->hyper.list.handle, 0);
        self->leaving = 1;
      }
    }
    handled = true;
  } else if (id == kJournalMsgPrevPage) {
    support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
  } else if (id == kJournalMsgNextPage) {
    support::supportPinataMsg_Send_JournalOpenContents(self->page->section, static_cast<uint32_t>(self->page->top) + 14u);
  }
  if (handled) {
    JournalAnswerAction(msg, 1);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82607DF8, JournalContents__GameMessageHandler);

// meGetTagClassAndHowToFromSection(section, tagClasses, howTos): the journal section's tag classes (five, 46 for none)
// and how to pages (two, 0 for none). Sections 3 to 47; the others have none.
void meGetTagClassAndHowToFromSection(uint32_t section, int32_t* tagClasses, int32_t* howTos) {
  for (uint32_t index = 0; index < kTagClasses; ++index) {
    tagClasses[index] = kNoTagClass;
  }
  howTos[0] = 0;
  howTos[1] = 0;
  const auto set = [tagClasses, howTos](std::initializer_list<int32_t> classes, std::initializer_list<int32_t> pages = {}) {
    int32_t* tagClass = tagClasses;
    for (const int32_t value : classes) {
      *tagClass++ = value;
    }
    int32_t* howTo = howTos;
    for (const int32_t value : pages) {
      *howTo++ = value;
    }
  };
  switch (section) {
    case 3: set({0}); break;
    case 8: set({34}); break;
    case 17: set({4}); break;
    case 18: set({25}); break;
    case 21: set({22}); break;
    case 22: set({35}); break;
    case 23: set({33}, {1}); break;
    case 24: set({23}, {2, 17}); break;
    case 25: set({14}, {16}); break;
    case 26: set({37}, {3}); break;
    case 27: set({44}); break;
    case 28: set({38}); break;
    case 29: set({27, 24, 39, 42, 13}, {21}); break;
    case 30: set({18, 41}); break;
    case 31: set({18}, {5}); break;
    case 32: set({18, 41}); break;
    case 33: set({27}); break;
    case 34: case 35: case 38: case 39: set({5}); break;
    case 36: case 37: set({6}); break;
    case 40: set({28}, {4}); break;
    case 41: set({17}); break;
    case 42: case 43: case 44: case 45: case 46: set({2}); break;
    case 47: set({30, 2}); break;
    default: break;
  }
}
DETIP_NATIVE(sub_826080D8, meGetTagClassAndHowToFromSection);

// JournalContents_meCompareSectionListEntries(a, b): the entries' names in collation order; between two equal names of
// tags 390 to 393 the tail names of their icons decide. 1, -1 or 0.
int32_t JournalContents_meCompareSectionListEntries(const void* a, const void* b) {
  const auto* first = static_cast<const JournalContentsEntry_s*>(a);
  const auto* second = static_cast<const JournalContentsEntry_s*>(b);
  const int32_t order = libcmt::wcscoll(first->name, second->name);
  if (order > 0) {
    return 1;
  }
  if (order < 0) {
    return -1;
  }
  const auto ranked = [](const JournalContentsEntry_s* entry) { return entry->tag >= 390 && entry->tag <= 393; };
  if (!ranked(first) || !ranked(second)) {
    return 0;
  }
  char nameA[128];
  char nameB[128];
  asset::assetDbFindByHash(nameA, first->icon);
  asset::assetDbFindByHash(nameB, second->icon);
  const char* tailB = asset::assetIdGetTailString(nameB);
  const char* tailA = asset::assetIdGetTailString(nameA);
  const int32_t tails = gl::glStringCompare(tailA, tailB);
  if (tails > 0) {
    return 1;
  }
  return tails < 0 ? -1 : 0;
}
DETIP_NATIVE(sub_82608348, JournalContents_meCompareSectionListEntries);

// JournalContents::_MeInitAndSortSectionList(this): with no other user, the section list is built: every how to page
// the player has seen for the how to section, else the seen tags of the section's classes sorted by name with the
// section's seen how to pages put in front. Then one more user.
void JournalContents___MeInitAndSortSectionList(JournalContents_s* self) {
  if (gSectionUsers == 0) {
    ds::dsList2ConstructX(&gSections, static_cast<int32_t>(sizeof(JournalContentsEntry_s)), static_cast<int32_t>(kEntryGrow), 0);
    const uint32_t section = self->page->section;
    int32_t howTos[kHowTos] = {0, 0};
    int32_t tagClasses[kTagClasses];
    if (section == kSectionHowToOnly) {
      JournalContents___MeAddHowToEntries(self);
    } else {
      meGetTagClassAndHowToFromSection(section, tagClasses, howTos);
      for (const int32_t tagClass : tagClasses) {
        if (tagClass != kNoTagClass) {
          JournalContents___MeAddTagsOfClass(self, tagClass);
        }
      }
    }
    if (gSections.top.get() > gSections.base.get()) {
      crt::qsort(gSections.base.get(), gSections.listSize, gSections.blockSize, JournalContents_meCompareSectionListEntries);
    }
    for (const int32_t page : howTos) {
      if (page <= 0) {
        continue;
      }
      player::playerInst_s* player = uiGetUiPlayer();
      if (player == nullptr || !PlayerSawHowTo(player, static_cast<uint32_t>(page))) {
        continue;
      }
      FillHowToEntry(InsertAtFront(&gSections), static_cast<uint32_t>(page), kContentsNameChars - 1);
    }
  }
  ++gSectionUsers;
}
DETIP_NATIVE(sub_82608418, JournalContents___MeInitAndSortSectionList);

namespace {

// A tag of the class put in the contents when it is usable, the player has seen it and its section is the page's (the
// body of _MeAddTagsOfClass's loop).
void AddTagEntry(const JournalContents_s* self, int32_t tag, int32_t tagClass) {
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return;
  }
  player::playerInst_s* player = uiGetUiPlayer();
  if (player == nullptr || !PlayerSawTag(player, tag)) {
    return;
  }
  if (uiXuiIngameJournalGetSectionForTag(tag, tagClass) != static_cast<int32_t>(self->page->section)) {
    return;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  if (support::supportPinataTagClassify(stats->ownTag) != kTagClassKeepsOut && stats->excludeFromJournal == 0) {
    auto* entry = static_cast<JournalContentsEntry_s*>(ds::dsList2Insert(&gSections));
    entry->kind = kContentsEntryTag;
    entry->tag = tag;
    stats::statsCommonGetIconAid(stats, entry->icon);
    const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(stats);
    libcmt::wcsncpy_s(entry->name, kContentsNameChars - 1, name, kContentsNameChars - 2);
  }
  --unit->refCount;
}

}  // namespace

// JournalContents::_MeAddTagsOfClass(this, tagClass): every usable tag of the class the player has seen (message 653)
// whose journal section is the page's gets an entry with its icon and name, unless its stats leave it out (class 26, or
// excluded from the journal). Class 46 is the single tag 0. The stats unit is let go without a test, as the original
// does. Natively the class's mod tags follow.
void JournalContents___MeAddTagsOfClass(JournalContents_s* self, int32_t tagClass) {
  const int32_t end = tagClass == kNoTagClass ? 1 : support::supportPinataTagClassLastTag(tagClass);
  for (int32_t tag = support::supportPinataTagClassifyGetFirstUsableTag(tagClass); tag < end; ++tag) {
    AddTagEntry(self, tag, tagClass);
  }
  for (const int32_t modTag : tags::ClassModTags(tagClass)) {
    AddTagEntry(self, modTag, tagClass);
  }
}
DETIP_NATIVE(sub_82608688, JournalContents___MeAddTagsOfClass);

// JournalContents::_MeAddHowToEntries(this): every how to page 1 to 38 the player has seen gets an entry, the couch
// only pages 6, 28 and 32 left out while the couch player has the ui.
void JournalContents___MeAddHowToEntries([[maybe_unused]] JournalContents_s* self) {
  for (uint32_t page = 1; page < kHowToPages; ++page) {
    player::playerInst_s* player = uiGetUiPlayer();
    if (player == nullptr || !PlayerSawHowTo(player, page)) {
      continue;
    }
    bool couchOnly = false;
    for (const uint32_t couch : kCouchHowTos) {
      couchOnly = couchOnly || page == couch;
    }
    if (couchOnly && player::playerInstGetJustForFunFlag() != 0) {
      continue;
    }
    // The inlined dsList2Insert: grown by its grow size when full.
    uint8_t* entry = gSections.top.get();
    if (entry == gSections.max.get()) {
      ds::meRealloc(&gSections, gSections.allocSize);
      entry = gSections.top.get();
    }
    gSections.listSize = static_cast<uint16_t>(gSections.listSize + 1);
    gSections.top = entry + gSections.blockSize;
    FillHowToEntry(reinterpret_cast<JournalContentsEntry_s*>(entry), page, kContentsNameChars);
  }
}
DETIP_NATIVE(sub_82608810, JournalContents___MeAddHowToEntries);

// JournalContents::ListScalarDeletingDestructor(this, flags): a journal page list back to an XuiClassList_c with
// nothing to show, its items freed, and itself freed when bit 0 of the flags asks for it. Returns the list. The
// computer records, residents and most valuable lists share it.
void* JournalContents__ListScalarDeletingDestructor(void* self, uint32_t flags) {
  auto* list = static_cast<JournalContentsList_s*>(self);
  list->entries = nullptr;
  list->hyper.list.vtable = XuiClassList_cGetFuncs();
  list->first = 0;
  list->count = 0;
  gl::glMemFree(list->hyper.list.items.get());
  list->hyper.list.items = nullptr;
  if ((flags & 1u) != 0) {
    gl::glMemFree(list);
  }
  return list;
}
DETIP_NATIVE(sub_82608968, JournalContents__ListScalarDeletingDestructor);

// JournalContentsList::_MeInitHyperListUnit(this, unit, item, index): the unit of the section entry at the list's
// first plus index: its name as the item's html text, a live link to its tag (or how to page), the entry's icon when it
// has one. Returns 1.
uint32_t JournalContentsList___MeInitHyperListUnit(JournalContentsList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  JournalContentsEntry_s* entry = SectionEntry(self->entries, self->first + index);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, entry->name, 0, 0, 8, 0);
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = 1;
  link.shown = 1;
  link.data = entry->tag;
  link.gameId.id = 0;
  link.gameId.key = 0xFF;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  uint64_t icon = 0;
  std::memcpy(&icon, entry->icon, sizeof(icon));
  if (icon != 0) {
    uiXuiClassListItemSetImage(item, 0, entry->icon);
  }
  unit->data.pointer = entry;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_826089D0, JournalContentsList___MeInitHyperListUnit);

// uiXuiIngameJournalContentsRegisterClasses(): the contents page (a XuiScene) and its list (a XuiList, with the shared
// DestroyInstance of the journal's lists) registered.
void uiXuiIngameJournalContentsRegisterClasses() {
  RegisterSceneClass(u"JournalContents", JournalContents__CreateInstance);
  JournalRegisterListClass(u"JournalContentsList", JournalContentsList__CreateInstance);
}
DETIP_NATIVE(sub_82608AB8, uiXuiIngameJournalContentsRegisterClasses);

// contentsEntry_Serialise(stream, entry): a section entry's kind and tag (their results not kept, as the original does)
// and its 256 name characters, read or written. Natively a pinata's tag goes by its key (docs/native_tags.md 3.5); any
// other kind's word is no tag. Returns 1.
int32_t contentsEntry_Serialise(serialise::serialiseStream_s* stream, JournalContentsEntry_s* entry) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(JournalContentsEntry_s)));
  RWIntLeaveSuccess(stream, &entry->kind, "type");  // 0x8210CDC4
  if (entry->kind == kContentsEntryTag) {
    RWTagLeaveSuccess(stream, &entry->tag, "tag");  // 0x8210CDDC
  } else {
    RWIntLeaveSuccess(stream, &entry->tag, "tag");
  }
  stream->isSerialisingLoop = 1;
  for (char16_t& character : entry->name) {
    RWShort(stream, reinterpret_cast<uint16_t*>(&character), "text");  // 0x8210B468
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_82608BE8, contentsEntry_Serialise);

}  // namespace detip::native::ui

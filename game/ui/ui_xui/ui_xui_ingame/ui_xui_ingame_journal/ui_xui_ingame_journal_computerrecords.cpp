// ui_xui_ingame_journal_computerrecords, native: the journal's computer records pages (JournalComputerRecords, scene
// 67), two lists of seven entries side by side with back and forward buttons and the journal cursor. The records are
// every pinata the player has seen, sorted by name; an entry the player has opens the pinata's journal page.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_computerrecords.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_residents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneRecords = 67;
constexpr uint32_t kEntriesPerList = 7;
constexpr uint32_t kEntryGrow = 7;
constexpr int32_t kTagClassKeepsOut = 26;    // supportPinataTagClassify's class of tags the records leave out
constexpr uint32_t kMsgSeenTag = 653;        // has the player seen the tag (stat 21), answered in value
constexpr uint32_t kSeenTagStat = 21;
constexpr uint32_t kHadStat = 25;            // the auto player stat of a pinata the player has had

constexpr const char16_t* kIdList1 = u"list_Entries1";           // 0x821536C4
constexpr const char16_t* kIdList2 = u"list_Entries2";           // 0x82153B00
constexpr const char16_t* kIdCursor = u"button_Cursor";          // 0x8214BEA4
constexpr const char16_t* kIdBack = u"backButton";               // 0x82153520
constexpr const char16_t* kIdForward = u"forwardButton";         // 0x82153538
constexpr const char16_t* kIdBackDpad = u"backButtonDpad";       // 0x82153B1C
constexpr const char16_t* kIdForwardDpad = u"forwardButtonDpad"; // 0x82153B3C
constexpr const char16_t* kEntryVisual = u"NEW_journal_reqs_entry";  // 0x8214B564
constexpr uint32_t kEntryVisualChars = 32;

// The records (0x83DC3610, a dsList2_s of JournalComputerRecordsEntry_s) and how many pages use them (0x83DC3624).
ds::dsList2_s gRecords = {};
uint32_t gRecordsUsers = 0;

// The class lookups the getter and the selection callback make once.
bool gListLookedUp = false;
bool gRecordsLookedUp = false;

JournalComputerRecordsList_s* ListOf(const JournalComputerRecords_s* self, uint32_t side) {
  return JournalComputerRecordsList__GetObjectFromHandle(self->lists[side]);
}

}  // namespace

// JournalComputerRecords's vtable (vtbl_JournalComputerRecords 0x82153B60): its selection change slot is
// JournalContents::OnNotifySelChanged (the contents page's code serves both).
const JournalPageFuncs_s* JournalComputerRecordsGetFuncs() {
  static const JournalPageFuncs_s* const table = [] {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return JournalComputerRecords__OnInit(JournalSceneOf<JournalComputerRecords_s>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalComputerRecords__OnDestroy(JournalSceneOf<JournalComputerRecords_s>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { JournalComputerRecords__OnTick(JournalSceneOf<JournalComputerRecords_s>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { JournalComputerRecords__OnOpenShow(JournalSceneOf<JournalComputerRecords_s>(scene)); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return JournalComputerRecords__OnPressing(JournalSceneOf<JournalComputerRecords_s>(scene), object, key); };
    funcs->scene.onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle target, [[maybe_unused]] uiXuiHandle control) { return JournalComputerRecords__MeEntryIfAny(JournalSceneOf<JournalComputerRecords_s>(scene), target); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalComputerRecords__GameMessageHandler(JournalSceneOf<JournalComputerRecords_s>(scene), msg); };
    funcs->onNotifySelChanged = +[](uiXuiScene_s* scene, uiXuiHandle source, uint32_t a, uint32_t* handled) { return JournalContents__OnNotifySelChanged(JournalSceneOf<JournalContents_s>(scene), source, a, handled); };
    return funcs;
  }();
  return table;
}

// JournalComputerRecordsList's vtable (vtbl_JournalComputerRecordsList 0x82153C00): the hyper list's with the journal
// lists' message map, the shared deleting destructor and item count, and its own unit filler.
const uiXuiHyperListFuncs_s* JournalComputerRecordsListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = JournalContents__ListScalarDeletingDestructor;
    funcs->list.getItemCount = AwardList__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalComputerRecordsList___MeInitHyperListUnit(static_cast<JournalComputerRecordsList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalComputerRecords::CreateInstance(hObj, out): a new records page (scene 67), its handles, page and cursor
// cleared. S_OK, or E_OUTOFMEMORY.
int32_t JournalComputerRecords__CreateInstance(uiXuiHandle object, void** out) {
  JournalComputerRecords_s* page = NewSceneInstance<JournalComputerRecords_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&page->base, kSceneRecords);
  page->base.scene.vtable = &JournalComputerRecordsGetFuncs()->scene;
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
DETIP_NATIVE(sub_826061C8, JournalComputerRecords__CreateInstance);

// JournalComputerRecordsList::GetObjectFromHandle(handle): the records list of a handle.
JournalComputerRecordsList_s* JournalComputerRecordsList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<JournalComputerRecordsList_s>(handle, gListLookedUp, u"JournalComputerRecordsList", u"XuiList");
}
DETIP_NATIVE(sub_82606268, JournalComputerRecordsList__GetObjectFromHandle);

// JournalComputerRecordsList::CreateInstance(hObj, out): a new records list with its entry visual named and nothing to
// show. S_OK, or E_OUTOFMEMORY.
int32_t JournalComputerRecordsList__CreateInstance(uiXuiHandle object, void** out) {
  JournalComputerRecordsList_s* list = NewSceneInstance<JournalComputerRecordsList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalComputerRecordsListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kEntryVisualChars, kEntryVisual, kEntryVisualChars - 1);
  list->entries = nullptr;
  list->first = 0;
  list->count = 0;
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_826062E0, JournalComputerRecordsList__CreateInstance);

// JournalComputerRecords::OnOpenShow(this) (name proposed): the scene's own open, then the focus to the list it had.
// The contents page's open slot too.
void JournalComputerRecords__OnOpenShow(JournalComputerRecords_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  uiXuiElementSetFocus(self->lists[self->side], self->base.scene.user);
}
DETIP_NATIVE(sub_826066C0, JournalComputerRecords__OnOpenShow);

// JournalComputerRecords::OnDestroy(this): the cursor deleted, the menus' default abilities back, and the records
// destroyed with their last user.
void JournalComputerRecords__OnDestroy(JournalComputerRecords_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
  --gRecordsUsers;
  if (gRecordsUsers == 0) {
    ds::dsList2Destruct(&gRecords);
  }
}
DETIP_NATIVE(sub_82606708, JournalComputerRecords__OnDestroy);

// JournalComputerRecords::OnTick(this, seconds): a change of the page's focus updates the buttons, the lists' locks and
// whether the focused entry can be accepted (the cursor lit or dimmed); then the cursor ticks.
void JournalComputerRecords__OnTick(JournalComputerRecords_s* self, float seconds) {
  const int32_t page = self->page->focused;
  if (self->shownPage != page) {
    self->shownPage = page;
    int32_t accept = page;
    JournalComputerRecords___MeUpdateBackForwardButtons(self, static_cast<uint32_t>(page));
    for (uint32_t side = 0; side < kJournalContentsLists; ++side) {
      JournalComputerRecordsList_s* list = ListOf(self, side);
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
DETIP_NATIVE(sub_82606768, JournalComputerRecords__OnTick);

// JournalComputerRecords::OnPressing(this, control, key): with the focus, a back button moves to the left list (or
// turns the journal's page back from it) and a forward button to the right list (or turns the page on); the selection
// to restore is clamped into the new list and the page told (vtable +156). The shoulder keys are left to the journal.
// Returns 1 when the lists switched or the page has no focus, 0 otherwise.
uint32_t JournalComputerRecords__OnPressing(JournalComputerRecords_s* self, uiXuiHandle control, uint32_t key) {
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
  JournalComputerRecords___MeUpdateBackForwardButtons(self, 1);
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
  uint32_t handled = 0;
  const auto* funcs = reinterpret_cast<const JournalPageFuncs_s*>(self->base.scene.vtable.get());
  funcs->onNotifySelChanged(&self->base.scene, self->lists[self->side], 0, &handled);
  return 1;
}
DETIP_NATIVE(sub_82606878, JournalComputerRecords__OnPressing);

// JournalComputerRecords_meSelectionChangeCallback(list, a, unit, position, width, height, rotation): the records page
// the list sits on moves its cursor through JournalAwards::SetCursorStuff, as the original calls it.
void JournalComputerRecords_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const auto setCursor = [](JournalComputerRecords_s* page, uiXuiListItem_s* which, uiXuiHyperListUnit_s* selected, const ml::mlVec2* at, float w, float h, float r) { JournalAwards__SetCursorStuff(reinterpret_cast<JournalAwards_s*>(page), which, selected, at, w, h, r); };
  JournalListPageSelectionChanged<JournalComputerRecords_s>(list, item, unit, position, width, height, rotation, gRecordsLookedUp, u"JournalComputerRecords", setCursor);
}
DETIP_NATIVE(sub_826069F0, JournalComputerRecords_meSelectionChangeCallback);

// JournalComputerRecords::_MeUpdateBackForwardButtons(this, enabled): the journal's page buttons and each side's back
// and forward buttons enabled as the page and the focused side allow; all off when disabled or without the focus.
void JournalComputerRecords___MeUpdateBackForwardButtons(JournalComputerRecords_s* self, uint32_t enabled) {
  if (enabled == 0 || self->shownPage == 0) {
    for (const uiXuiHandle button : {self->backButton, self->forwardButton, self->backButtonDpad, self->forwardButtonDpad}) {
      uiXuiControlSetEnable(button, 0);
    }
    JournalShowPageButtons(self->page, 0, 0);
    return;
  }
  JournalPage_s* page = self->page;
  const uint32_t records = gRecords.listSize;
  uint32_t back = page->top > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->prevButton, back);
  uiXuiElementSetShow(page->navigation->prevButton, back);
  if (back != 0 || self->side == 1) {
    back = 1;
  }
  uiXuiControlSetEnable(self->backButton, back);
  uiXuiControlSetEnable(self->backButtonDpad, back);
  page = self->page;
  uint32_t forward = static_cast<int32_t>(records - static_cast<uint32_t>(page->top) - 14u) > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->nextButton, forward);
  uiXuiElementSetShow(page->navigation->nextButton, forward);
  const uint32_t rightRoom = self->side == 0 ? records - static_cast<uint32_t>(self->page->top) - 7u : 0u;
  if (forward != 0 || static_cast<int32_t>(rightRoom) > 0) {
    forward = 1;
  }
  uiXuiControlSetEnable(self->forwardButton, forward);
  uiXuiControlSetEnable(self->forwardButtonDpad, forward);
}
DETIP_NATIVE(sub_82606AA0, JournalComputerRecords___MeUpdateBackForwardButtons);

// JournalComputerRecords::_MeEntryIfAny(this, entry) (name proposed): the navigation target, or none once a back or
// close action disabled the lists. The contents page's navigate slot too.
uiXuiHandle JournalComputerRecords__MeEntryIfAny(JournalComputerRecords_s* self, uiXuiHandle entry) {
  return self->leaving != 0 ? 0u : entry;
}
DETIP_NATIVE(sub_82606C40, JournalComputerRecords__MeEntryIfAny);

// JournalComputerRecords::GameMessageHandler(this, msg): an action (295): accept opens the selected entry's tag page,
// back (81) navigates back a page, the other back (117) navigates back, close (82) closes the journal; an action
// started (294) of those disables both lists. 687 navigates back and 688 opens the records at the next page. The ones
// handled are answered; the scene's handling follows.
void JournalComputerRecords__GameMessageHandler(JournalComputerRecords_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  bool handled = false;
  if (id == kJournalMsgAction) {
    const uint32_t action = JournalActionOf(msg);
    if (action == kJournalActionAccept) {
      const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&ListOf(self, self->side)->hyper);
      if (unit != nullptr) {
        const auto* entry = static_cast<const JournalComputerRecordsEntry_s*>(unit->data.pointer.get());
        support::supportPinataMsg_Send_JournalOpenForTag(entry->tag, kJournalOpenTagPage);
      }
      handled = true;
    } else if (action == kJournalActionBack) {
      support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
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
    support::supportPinataMsg_Send_JournalOpenComputerRecords(static_cast<uint32_t>(self->page->top) + 14u);
  }
  if (handled) {
    JournalAnswerAction(msg, 1);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82606C58, JournalComputerRecords__GameMessageHandler);

// JournalComputerRecords::_MeAddTagsOfClass(this, tagClass): every usable species the player has seen (message 653)
// gets a record with its icon and name, unless its stats leave it out (class 26, or excluded from the journal), it is a
// pest pinata (its shortest name holds "pest") or it is not its own base tag. The class goes unused. The stats unit is
// let go without a test, as the original does. The original walks the tags from the Animal class's first usable one to
// 168 (below its last marker, 169); natively the species list (tags::SpeciesTag), the same tags for the base game.
void JournalComputerRecords___MeAddTagsOfClass([[maybe_unused]] JournalComputerRecords_s* self, [[maybe_unused]] uint32_t tagClass) {
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    const int32_t asTag = tags::SpeciesTag(species);
    if (support::supportPinataTagIsUsable(asTag) == 0) {
      continue;
    }
    player::playerInst_s* player = uiGetUiPlayer();
    if (player == nullptr) {
      continue;
    }
    player::playerMsgAutoStat_s msg;
    obj::objMsgInit(&msg.header, kMsgSeenTag);
    msg.tag = asTag;
    msg.stat = kSeenTagStat;
    msg.value = 0;
    player::playerInstSendMessage(player, &msg);
    if (msg.value == 0) {
      continue;
    }
    stats::statsManagerUnit_s* unit = stats::meLoadStats(asTag);
    const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
    const bool listed = support::supportPinataTagClassify(stats->ownTag) != kTagClassKeepsOut && stats->excludeFromJournal == 0;
    if (listed && (support::supportPinataTagClassify(asTag) != 0 || !tags::IsSour(asTag)) && support::supportPinataAnimalGetBaseTag(asTag) == asTag) {
      auto* entry = static_cast<JournalComputerRecordsEntry_s*>(ds::dsList2Insert(&gRecords));
      entry->tag = asTag;
      stats::statsCommonGetIconAid(stats, entry->icon);
      const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(stats);
      libcmt::wcsncpy_s(entry->name, kRecordsNameChars - 1, name, kRecordsNameChars - 2);
    }
    --unit->refCount;
  }
}
DETIP_NATIVE(sub_82606F50, JournalComputerRecords___MeAddTagsOfClass);

// JournalComputerRecords_meCompareSectionListEntries(a, b): the records' names in collation order: 1, -1 or 0.
int32_t JournalComputerRecords_meCompareSectionListEntries(const void* a, const void* b) {
  const int32_t order = libcmt::wcscoll(static_cast<const JournalComputerRecordsEntry_s*>(a)->name, static_cast<const JournalComputerRecordsEntry_s*>(b)->name);
  if (order > 0) {
    return 1;
  }
  return order < 0 ? -1 : 0;
}
DETIP_NATIVE(sub_82606F00, JournalComputerRecords_meCompareSectionListEntries);

// JournalComputerRecords::OnInit(this, init): the children found, the records built by their first user (the seen tags
// sorted by name), the cursor made (lit on a page with the focus), each list filled with up to seven records from the
// page's first (the second list seven on), the buttons and the journal's page buttons off, and the page view counted.
// The original stores through the cursor without testing it. Returns 1.
uint32_t JournalComputerRecords__OnInit(JournalComputerRecords_s* self, const JournalPageInit_s* init) {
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
  if (gRecordsUsers == 0) {
    ds::dsList2ConstructX(&gRecords, static_cast<int32_t>(sizeof(JournalComputerRecordsEntry_s)), static_cast<int32_t>(kEntryGrow), 0);
    JournalComputerRecords___MeAddTagsOfClass(self, 0);
    if (gRecords.top.get() > gRecords.base.get()) {
      crt::qsort(gRecords.base.get(), gRecords.listSize, gRecords.blockSize, JournalComputerRecords_meCompareSectionListEntries);
    }
  }
  ++gRecordsUsers;
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, JournalPageCursorData(self->page));
  const int32_t shown = self->shownPage;
  self->cursor = cursor;
  JournalLightCursor(cursor, shown);
  for (uint32_t side = 0; side < kJournalContentsLists; ++side) {
    const uint32_t first = static_cast<uint32_t>(self->page->top) + side * kEntriesPerList;
    JournalComputerRecordsList_s* list = ListOf(self, side);
    const ds::dsList_s* items = list->hyper.list.items;
    list->entries = &gRecords;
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
    list->hyper.selectionChanged = JournalComputerRecords_meSelectionChangeCallback;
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
DETIP_NATIVE(sub_82606380, JournalComputerRecords__OnInit);

// JournalComputerRecordsList::_MeInitHyperListUnit(this, unit, item, index): the unit of the record at the list's first
// plus index: its name as the item's html text, a link to its tag that is live while the player has had the pinata
// (auto stat 25), and its icon when it has one and is had. Returns 1.
uint32_t JournalComputerRecordsList___MeInitHyperListUnit(JournalComputerRecordsList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  const ds::dsList2_s* entries = self->entries;
  auto* entry = reinterpret_cast<JournalComputerRecordsEntry_s*>(entries->base.get() + (self->first + index) * entries->blockSize);
  const uint32_t had = support::supportPinataMsg_Send_QueryAutoPlayerStat(kHadStat, entry->tag, uiGetUiPlayer());
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, entry->name, 0, 0, 8, 0);
  uiXuiHyperListLink_s& link = unit->links[0];
  link.shown = static_cast<int32_t>(had);
  link.kind = 1;
  link.data = entry->tag;
  link.gameId.id = 0;
  link.gameId.key = 0xFF;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  uint64_t icon = 0;
  std::memcpy(&icon, entry->icon, sizeof(icon));
  if (icon != 0 && had != 0) {
    uiXuiClassListItemSetImage(item, 0, entry->icon);
  }
  unit->data.pointer = entry;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_826070D0, JournalComputerRecordsList___MeInitHyperListUnit);

// uiXuiIngameJournalComputerRecordsRegisterClasses(): the records page (a XuiScene) and its list (a XuiList)
// registered.
void uiXuiIngameJournalComputerRecordsRegisterClasses() {
  RegisterSceneClass(u"JournalComputerRecords", JournalComputerRecords__CreateInstance);
  JournalRegisterListClass(u"JournalComputerRecordsList", JournalComputerRecordsList__CreateInstance);
}
DETIP_NATIVE(sub_82607200, uiXuiIngameJournalComputerRecordsRegisterClasses);

}  // namespace detip::native::ui

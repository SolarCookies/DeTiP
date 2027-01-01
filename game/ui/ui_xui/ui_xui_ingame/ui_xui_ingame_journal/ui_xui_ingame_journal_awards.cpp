// ui_xui_ingame_journal_awards, native: the journal's award pages (JournalAwards and its animal, plant and tool pages,
// scenes 55 to 57). A page shows one or two AwardLists of six awards each under the journal page it was opened for; the
// awards come from the award entries every award list shares.

#include <algorithm>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_residents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneAnimal = 55;
constexpr int32_t kScenePlant = 56;
constexpr int32_t kSceneTool = 57;

// The page kinds, each with its own vtable (they differ in OnInit only).
constexpr int32_t kKindAwards = 0;
constexpr int32_t kKindAnimal = 1;
constexpr int32_t kKindPlant = 2;
constexpr int32_t kKindTool = 3;

constexpr const char16_t* kIdBack = u"backButton";          // 0x82153520
constexpr const char16_t* kIdForward = u"forwardButton";    // 0x82153538
constexpr const char16_t* kIdCursor = u"button_Cursor";     // 0x8214BEA4
constexpr const char16_t* kIdList = u"list_Entries";        // 0x82153554
constexpr const char16_t* kIdSecondList = u"list_Entries1"; // 0x821536C4

// The column headers each kind sets its loc texts on.
constexpr const char16_t* kAnimalHeaders[] = {u"text_Pinata", u"text_Level", u"text_Visit", u"text_Reside", u"text_Romance", u"text_MasterBreeder", u"text_Variants"};  // 0x82153570 to 0x82153614
constexpr const char16_t* kPlantHeaders[] = {u"text_Plant", u"text_Level", u"text_Maturity", u"text_Catalzed1", u"text_Catalzed2", u"text_Catalzed3"};  // 0x82153630 to 0x821536A4
constexpr const char16_t* kToolHeaders[] = {u"text_Tool", u"text_Level", u"text_Received", u"text_Tool1", u"text_Level1", u"text_Received1"};  // 0x821536E0 to 0x82153740

// How many award pages are open (0x83DC3608): the last to close lets the award entries go.
uint32_t gAwardPagesOpen = 0;

// The class lookups the getters and the selection callback make once.
bool gAwardListLookedUp = false;
bool gAwardsLookedUp = false;

uiAwardList_s* ListOf(const JournalAwards_s* self, int32_t index) {
  return AwardList__GetObjectFromHandle(self->lists[index]);
}

// The page's fields cleared, as both the constructor and the base CreateInstance do.
void ClearFields(JournalAwards_s* page) {
  page->lists[0] = 0;
  page->lists[1] = 0;
  page->backButton = 0;
  page->forwardButton = 0;
  page->cursorButton = 0;
  page->listCount = 0;
  page->cursor = nullptr;
  page->page = nullptr;
  page->leaving = 0;
}

// A kind's CreateInstance: a page for `scene` (the scene constructed) with the kind's vtable. S_OK, or E_OUTOFMEMORY.
int32_t CreatePage(uiXuiHandle object, void** out, int32_t scene, int32_t kind) {
  JournalAwards_s* page = NewSceneInstance<JournalAwards_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  JournalAwards__JournalAwards(page, scene);
  page->base.scene.vtable = &JournalAwardsGetFuncs(kind)->scene;
  return BindSceneInstance(&page->base, object, out);
}

// A kind's OnInit: its column headers' loc texts set, then the page's own.
template <size_t N>
uint32_t InitPage(JournalAwards_s* self, const JournalPageInit_s* init, const char16_t* const (&headers)[N]) {
  for (const char16_t* header : headers) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, header, nullptr);
  }
  return JournalAwards__OnInit(self, init);
}

// The award page's slot of the selection change (vtable +156) called on the current list with nothing handled yet.
void NotifyCurrentList(JournalAwards_s* self) {
  uint32_t handled = 0;
  const auto* funcs = reinterpret_cast<const JournalPageFuncs_s*>(self->base.scene.vtable.get());
  funcs->onNotifySelChanged(&self->base.scene, self->lists[self->currentList], 0, &handled);
}

}  // namespace

// The award pages' vtables (vtbl_JournalAwards 0x82153760, vtbl_JournalAwardsAnimal 0x82153800, vtbl_JournalAwardsPlant
// 0x821538A0, vtbl_JournalAwardsTool 0x82153940): the same slots but for OnInit.
const JournalPageFuncs_s* JournalAwardsGetFuncs(int32_t kind) {
  static const auto build = [](uiXuiSceneInitFunc onInit) {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = onInit;
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalAwards__OnDestroy(JournalSceneOf<JournalAwards_s>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { JournalAwards__OnTick(JournalSceneOf<JournalAwards_s>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { JournalAwards__OnOpenShow(JournalSceneOf<JournalAwards_s>(scene)); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return JournalAwards__OnPressing(JournalSceneOf<JournalAwards_s>(scene), object, key); };
    funcs->scene.onControlNavigate = JournalResidents__OnControlNavigate;
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalAwards__GameMessageHandler(JournalSceneOf<JournalAwards_s>(scene), msg); };
    funcs->onNotifySelChanged = +[](uiXuiScene_s* scene, uiXuiHandle source, uint32_t a, uint32_t* handled) { return JournalAwards__OnNotifySelChanged(JournalSceneOf<JournalAwards_s>(scene), source, a, handled); };
    return funcs;
  };
  static const JournalPageFuncs_s* const tables[] = {
      build(+[](uiXuiScene_s* scene, void* init) { return JournalAwards__OnInit(JournalSceneOf<JournalAwards_s>(scene), static_cast<const JournalPageInit_s*>(init)); }),
      build(+[](uiXuiScene_s* scene, void* init) { return JournalAwardsAnimal__OnInit(JournalSceneOf<JournalAwards_s>(scene), static_cast<const JournalPageInit_s*>(init)); }),
      build(+[](uiXuiScene_s* scene, void* init) { return JournalAwardsPlant__OnInit(JournalSceneOf<JournalAwards_s>(scene), static_cast<const JournalPageInit_s*>(init)); }),
      build(+[](uiXuiScene_s* scene, void* init) { return JournalAwardsTool__OnInit(JournalSceneOf<JournalAwards_s>(scene), static_cast<const JournalPageInit_s*>(init)); }),
  };
  return tables[kind];
}

// AwardList::GetObjectFromHandle(handle): the award list object of a handle.
uiAwardList_s* AwardList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<uiAwardList_s>(handle, gAwardListLookedUp, u"AwardList", u"XuiList");
}
DETIP_NATIVE(sub_826048F8, AwardList__GetObjectFromHandle);

// JournalAwards::CreateInstance(hObj, out): a bare award page (without the scene's constructor), its fields cleared.
// S_OK, or E_OUTOFMEMORY.
int32_t JournalAwards__CreateInstance(uiXuiHandle object, void** out) {
  JournalAwards_s* page = NewSceneInstance<JournalAwards_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  page->base.scene.handle = 0;
  page->base.scene.vtable = &JournalAwardsGetFuncs(kKindAwards)->scene;
  ClearFields(page);
  return BindSceneInstance(&page->base, object, out);
}
DETIP_NATIVE(sub_82604970, JournalAwards__CreateInstance);

int32_t JournalAwardsAnimal__CreateInstance(uiXuiHandle object, void** out) {
  return CreatePage(object, out, kSceneAnimal, kKindAnimal);
}
DETIP_NATIVE(sub_82604A10, JournalAwardsAnimal__CreateInstance);

int32_t JournalAwardsPlant__CreateInstance(uiXuiHandle object, void** out) {
  return CreatePage(object, out, kScenePlant, kKindPlant);
}
DETIP_NATIVE(sub_82604A88, JournalAwardsPlant__CreateInstance);

int32_t JournalAwardsTool__CreateInstance(uiXuiHandle object, void** out) {
  return CreatePage(object, out, kSceneTool, kKindTool);
}
DETIP_NATIVE(sub_82604B00, JournalAwardsTool__CreateInstance);

// JournalAwards::JournalAwards(this, scene): the scene constructed and the page's fields cleared. Returns this.
JournalAwards_s* JournalAwards__JournalAwards(JournalAwards_s* self, int32_t scene) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&self->base, scene);
  self->base.scene.vtable = &JournalAwardsGetFuncs(kKindAwards)->scene;
  ClearFields(self);
  return self;
}
DETIP_NATIVE(sub_82604B78, JournalAwards__JournalAwards);

// JournalAwards::OnInit(this, init): the page takes its journal page, finds its buttons and cursor control, makes its
// cursor (lit while the page has the focus) and fills its lists (a second list only while awards are left for it, else
// hidden and not counted); the buttons and the journal's page buttons start off. Returns 1.
uint32_t JournalAwards__OnInit(JournalAwards_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  uiXuiElementGetChildById(self->base.scene.handle, kIdBack, &self->backButton);
  uiXuiElementGetChildById(self->base.scene.handle, kIdForward, &self->forwardButton);
  uiXuiElementGetChildById(self->base.scene.handle, kIdCursor, &self->cursorButton);
  JournalPage_s* page = self->page;
  self->focused = page->focused;
  self->currentList = page->second != 0 ? 1 : 0;
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, JournalPageCursorData(self->page));
  const int32_t focused = self->focused;
  self->cursor = cursor;
  JournalLightCursor(cursor, focused);
  const ds::dsList2_s* awards = AwardListGetSharedEntries();
  for (int32_t index = 0; index < self->listCount; ++index) {
    const uint32_t first = static_cast<uint32_t>(self->page->top) + static_cast<uint32_t>(index) * kJournalAwardsPerList;
    uiAwardList_s* list = ListOf(self, index);
    if (index != 0 && !(static_cast<int32_t>(awards->listSize) > static_cast<int32_t>(first))) {
      uiXuiElementSetShow(list->hyper.list.handle, 0);
      --self->listCount;
      continue;
    }
    AwardList__FillList(list, 0, static_cast<int32_t>(first));  // the original passes the shared entries in the unused word
    list->hyper.selectionChanged = JournalAwards_meSelectionChangeCallback;
    const int32_t selection = index == 0 ? self->page->selection : self->page->secondSelection;
    XuiContainerSetCurSel(list->hyper.list.handle, selection);
    list->hyper.list.locked = self->focused == 0 ? 1u : 0u;
  }
  ++gAwardPagesOpen;
  uiXuiControlSetEnable(self->backButton, 0);
  uiXuiControlSetEnable(self->forwardButton, 0);
  JournalShowPageButtons(self->page, 0, 0);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_82604BE8, JournalAwards__OnInit);

// JournalAwards::OnOpenShow(this): the scene shown and the current list focused for the scene's user.
void JournalAwards__OnOpenShow(JournalAwards_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  uiXuiElementSetFocus(self->lists[self->currentList], self->base.scene.user);
}
DETIP_NATIVE(sub_82604E48, JournalAwards__OnOpenShow);

// JournalAwards::OnDestroy(this): the cursor freed; the last award page to go destroys the award entries; the page's
// view counts lowered.
void JournalAwards__OnDestroy(JournalAwards_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
  --gAwardPagesOpen;
  if (gAwardPagesOpen == 0) {
    for (int32_t index = 0; index < self->listCount; ++index) {
      ds::dsList2Destruct(ListOf(self, index)->entries);
    }
  }
  JournalUncountPage();
}
DETIP_NATIVE(sub_82604E90, JournalAwards__OnDestroy);

// JournalAwards::OnTick(this, seconds): a change of the journal page's focus updates the buttons, the lists' locks and
// the cursor (lit, and the link ability on, while the selected award of the current list is live); the cursor ticks.
void JournalAwards__OnTick(JournalAwards_s* self, float seconds) {
  const int32_t focused = self->page->focused;
  if (self->focused != focused) {
    self->focused = focused;
    JournalAwards___MeUpdateBackForwardButtons(self, static_cast<uint32_t>(focused));
    // Starts as the focus itself (not just 0 or 1) and stays so when no list is current.
    int32_t live = focused;
    for (int32_t index = 0; index < self->listCount; ++index) {
      uiAwardList_s* list = ListOf(self, index);
      list->hyper.list.locked = self->focused == 0 ? 1u : 0u;
      if (index == self->currentList && live != 0) {
        const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&list->hyper);
        if (unit != nullptr) {
          live = JournalUnitIsLive(unit) ? 1 : 0;
        }
      }
    }
    JournalLightCursor(self->cursor, live);
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalActionAccept, static_cast<uint32_t>(live));
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_82604F58, JournalAwards__OnTick);

// JournalAwards::OnPressing(this, control, key): with the focus, back on the first list turns the journal's page back
// and forward on the last list turns it on; otherwise they switch lists keeping the selection's row (clamped into the
// other list), and the page's selection follows (vtable +156). The shoulder keys are left to the journal. Returns 1
// when the lists switched or the page has no focus, 0 otherwise.
uint32_t JournalAwards__OnPressing(JournalAwards_s* self, uiXuiHandle control, uint32_t key) {
  if (self->focused == 0) {
    return 1;
  }
  if (key >= kJournalKeyShoulderFirst && key <= kJournalKeyShoulderLast) {
    return 0;
  }
  if (control == self->backButton) {
    if (self->currentList == 0) {
      JournalNavigation__PressPrevButton(self->page->navigation);
      return 0;
    }
  } else if (control == self->forwardButton) {
    const int32_t count = self->listCount;
    if (count - 1 == self->currentList) {
      JournalNavigation__PressNextButton(self->page->navigation);
      return 0;
    }
    if (count <= 1) {
      return 0;
    }
  } else {
    return 0;
  }
  int32_t selection = XuiContainerGetCurSel(self->lists[self->currentList]);
  const int32_t other = 1 - self->currentList;
  self->currentList = other;
  const int32_t last = CXuiList__GetItemCount(self->lists[other]) - 1;
  if (selection < 0) {
    selection = 0;
  } else if (selection > last) {
    selection = last;
  }
  uiXuiElementSetFocus(self->lists[self->currentList], self->base.scene.user);
  XuiContainerSetCurSel(self->lists[self->currentList], selection);
  JournalAwards___MeUpdateBackForwardButtons(self, 1);
  NotifyCurrentList(self);
  return 1;
}
DETIP_NATIVE(sub_82605078, JournalAwards__OnPressing);

// JournalAwards::_MeUpdateBackForwardButtons(this, show): shown with the focus: the journal's previous page while
// awards come before the page, back while there is a page or a list to go back to, the journal's next page while awards
// follow the page's lists, forward while there is one more list or page; otherwise all off.
void JournalAwards___MeUpdateBackForwardButtons(JournalAwards_s* self, uint32_t show) {
  if (show == 0 || self->focused == 0) {
    uiXuiControlSetEnable(self->backButton, 0);
    uiXuiControlSetEnable(self->forwardButton, 0);
    JournalShowPageButtons(self->page, 0, 0);
    return;
  }
  JournalPage_s* page = self->page;
  const int32_t total = static_cast<int32_t>(AwardListGetSharedEntries()->listSize);
  const uint32_t previous = page->top > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->prevButton, previous);
  uiXuiElementSetShow(page->navigation->prevButton, previous);
  uiXuiControlSetEnable(self->backButton, (previous != 0 || self->currentList == 1) ? 1u : 0u);
  page = self->page;
  const int32_t after = static_cast<int32_t>(static_cast<uint32_t>(self->listCount) * static_cast<uint32_t>(-6) - static_cast<uint32_t>(page->top)) + total;
  const uint32_t next = after > 0 ? 1u : 0u;
  uiXuiControlSetEnable(page->navigation->nextButton, next);
  uiXuiElementSetShow(page->navigation->nextButton, next);
  int32_t more = 0;
  if (self->listCount > 1 && self->currentList == 0) {
    more = static_cast<int32_t>(static_cast<uint32_t>(total) - static_cast<uint32_t>(self->page->top) - 6u);
  }
  uiXuiControlSetEnable(self->forwardButton, (next != 0 || more > 0) ? 1u : 0u);
}
DETIP_NATIVE(sub_82605208, JournalAwards___MeUpdateBackForwardButtons);

// JournalAwards::SetCursorStuff(this, a, unit, position, width, height, rotation): the page's cursor sent to the
// selected award. The computer records and contents pages call it on themselves too (their cursor and page words sit
// where the award page's cursor and focus do).
void JournalAwards__SetCursorStuff(JournalAwards_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  JournalListPageSetCursor(&self->base, self->cursor, self->focused, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_826056D8, JournalAwards__SetCursorStuff);

// JournalAwards_meSelectionChangeCallback(list, a, unit, position, width, height, rotation): the award page the list
// sits on moves its cursor.
void JournalAwards_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  JournalListPageSelectionChanged<JournalAwards_s>(list, item, unit, position, width, height, rotation, gAwardsLookedUp, u"JournalAwards", JournalAwards__SetCursorStuff);
}
DETIP_NATIVE(sub_826057C8, JournalAwards_meSelectionChangeCallback);

// JournalAwards::OnNotifySelChanged(this, source, a, handled): once the scene is initialised, a new selection of the
// current list is kept in the journal page (both selections and which list is current) and in the page before it when
// that one is of the same kind. Returns 0.
uint32_t JournalAwards__OnNotifySelChanged(JournalAwards_s* self, uiXuiHandle source, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t* handled) {
  if (self->base.scene.resultOk == 0) {
    return 0;
  }
  const uiXuiHandle current = self->lists[self->currentList];
  if (source != current) {
    return 0;
  }
  const int32_t selection = XuiContainerGetCurSel(current);
  if (selection == -1) {
    return 0;
  }
  self->page->selection = selection;
  self->page->secondSelection = selection;
  self->page->second = self->currentList != 0 ? 1 : 0;
  JournalPage_s* page = self->page;
  JournalPage_s* previous = JournalPageGetPrevious(page);
  if (previous == nullptr) {
    return 0;
  }
  if (static_cast<int32_t>(previous->unknown_00) == static_cast<int32_t>(page->unknown_00)) {
    JournalPage_s* before = JournalPageGetPrevious(self->page);
    before->selection = selection;
    before->secondSelection = selection;
  }
  return 0;
}
DETIP_NATIVE(sub_82605878, JournalAwards__OnNotifySelChanged);

// JournalAwardsAnimal::OnInit(this, init): one list with the animal award columns. Returns the page's OnInit.
uint32_t JournalAwardsAnimal__OnInit(JournalAwards_s* self, const JournalPageInit_s* init) {
  uiXuiElementGetChildById(self->base.scene.handle, kIdList, &self->lists[0]);
  self->listCount = 1;
  return InitPage(self, init, kAnimalHeaders);
}
DETIP_NATIVE(sub_82605968, JournalAwardsAnimal__OnInit);

// JournalAwardsPlant::OnInit(this, init): one list with the plant award columns. Returns the page's OnInit.
uint32_t JournalAwardsPlant__OnInit(JournalAwards_s* self, const JournalPageInit_s* init) {
  uiXuiElementGetChildById(self->base.scene.handle, kIdList, &self->lists[0]);
  self->listCount = 1;
  return InitPage(self, init, kPlantHeaders);
}
DETIP_NATIVE(sub_82605A50, JournalAwardsPlant__OnInit);

// JournalAwardsTool::OnInit(this, init): two lists with the tool award columns. Returns the page's OnInit.
uint32_t JournalAwardsTool__OnInit(JournalAwards_s* self, const JournalPageInit_s* init) {
  uiXuiElementGetChildById(self->base.scene.handle, kIdList, &self->lists[0]);
  uiXuiElementGetChildById(self->base.scene.handle, kIdSecondList, &self->lists[1]);
  self->listCount = 2;
  return InitPage(self, init, kToolHeaders);
}
DETIP_NATIVE(sub_82605B28, JournalAwardsTool__OnInit);

// uiXuiIngameJournalAwardsRegisterClasses(): the award page and its three kinds registered over XuiScene.
void uiXuiIngameJournalAwardsRegisterClasses() {
  RegisterSceneClass(u"JournalAwards", JournalAwards__CreateInstance);
  RegisterSceneClass(u"JournalAwardsAnimal", JournalAwardsAnimal__CreateInstance);
  RegisterSceneClass(u"JournalAwardsPlant", JournalAwardsPlant__CreateInstance);
  RegisterSceneClass(u"JournalAwardsTool", JournalAwardsTool__CreateInstance);
}
DETIP_NATIVE(sub_82605C10, uiXuiIngameJournalAwardsRegisterClasses);

// JournalAwards::GameMessageHandler(this, msg): 688 sends the awards opened at the page's next lists and the current
// list's selection; 687 tells the page its selection (vtable +156) and navigates back; an action started (294) of 80 to
// 82 or 117 disables every list and marks the page left; an action (295): 80 opens the journal for the selected award's
// tag (when its link is one), 81 and 117 navigate back, 82 closes the journal. The ones handled are answered; the
// scene's handling follows.
void JournalAwards__GameMessageHandler(JournalAwards_s* self, obj::objMsg_s* msg) {
  const auto handled = [self, msg] {
    JournalAnswerAction(msg, 1);
    XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
  };
  const uint32_t id = msg->id;
  if (id == kJournalMsgNextPage) {
    const uint32_t first = static_cast<uint32_t>(self->listCount) * kJournalAwardsPerList + static_cast<uint32_t>(self->page->top);
    const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(self->lists[self->currentList]));
    support::supportPinataMsg_Send_JournalOpenAwards(self->page->unknown_10, first, selection);
  } else if (id == kJournalMsgPrevPage) {
    NotifyCurrentList(self);
    support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
  } else if (id == kJournalMsgActionStarted) {
    const auto* action = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
    if (action->action != nullptr) {
      const int32_t ability = static_cast<int32_t>(action->action->action);
      if (ability >= 80 && (ability <= 82 || ability == 117)) {
        for (int32_t index = 0; index < self->listCount; ++index) {
          uiXuiControlSetEnable(ListOf(self, index)->hyper.list.handle, 0);
        }
        self->leaving = 1;
      }
    }
    handled();
    return;
  } else if (id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kJournalActionAccept: {
        uiAwardList_s* list = ListOf(self, self->currentList);
        const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&list->hyper);
        if (unit != nullptr) {
          const uiXuiHyperListLink_s& link = unit->links[unit->selected];
          if (link.kind == kHyperLinkTag) {
            support::supportPinataMsg_Send_JournalOpenForTag(link.data, kJournalOpenTagPage);
          }
        }
        handled();
        return;
      }
      case kJournalActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 1);
        handled();
        return;
      case kJournalActionClose:
        XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalAbilityClose, 0);
        uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
        handled();
        return;
      case kJournalActionAltBack:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        handled();
        return;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82605388, JournalAwards__GameMessageHandler);

// CXuiList::GetItemCount(list): the list's item count, 0 when the message fails or the count is negative.
int32_t CXuiList__GetItemCount(uiXuiHandle list) {
  int32_t data[2];
  uiXuiMessage_s msg;
  CXuiList__XuiMessageGetItemCount(&msg, data, 0);
  if (uiXuiSendMessage(list, &msg) < 0) {
    return 0;
  }
  const int32_t count = data[1];
  return std::max(0, count);
}
DETIP_NATIVE(sub_82605E70, CXuiList__GetItemCount);

// XuiMessageGetItemCount(msg, data, a): the get item count message (2012) with its 8 byte block, the block's first word
// cleared (`a` goes unused). The original returns what XuiMessageExtra leaves in r3, which no caller reads.
void CXuiList__XuiMessageGetItemCount(uiXuiMessage_s* msg, int32_t* data, [[maybe_unused]] uint32_t a) {
  uiXuiMessageInit(msg, kXmGetItemCountAll);
  uiXuiMessageExtra(msg, data, static_cast<uint32_t>(sizeof(int32_t) * 2));
  data[0] = 0;
}
DETIP_NATIVE(sub_82605ED0, CXuiList__XuiMessageGetItemCount);

}  // namespace detip::native::ui

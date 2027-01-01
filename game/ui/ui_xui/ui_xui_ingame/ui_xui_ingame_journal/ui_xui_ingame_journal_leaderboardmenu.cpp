// ui_xui_ingame_journal_leaderboardmenu, native: the journal's leaderboard menu, a list of every leaderboard the game
// keeps (the unranked ones first, the rest by name), which opens the chosen one.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboard_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboardmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_residents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneLeaderboardMenu = 58;
constexpr const char16_t* kNameMenu = u"Ingame_Journal_LeaderboardMenu";           // 0x821547C4
constexpr const char16_t* kNameMenuList = u"Ingame_Journal_LeaderboardMenu_List";  // 0x82154808
constexpr const char16_t* kNameXuiList = u"XuiList";                               // 0x82127F9C
constexpr const char16_t* kNameXuiScene = u"XuiScene";                             // 0x82127A3C
constexpr const char16_t* kEntryVisual = u"NEW_journal_option_entry";              // 0x8215415C

constexpr uint32_t kMsgActionPre = 294;
constexpr uint32_t kMsgAction = 295;
constexpr uint32_t kMsgOpenPage = 686;
constexpr uint32_t kActionOpen = 80;
constexpr uint32_t kActionBack = 81;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kAbilityJournal = 194;
constexpr uint32_t kOpenCountJournal = 128;

constexpr int32_t kUnrankedTag = 1;
constexpr uint32_t kCompareLength = 2048;

// The 686 message that opens a leaderboard's page: kind 12 of no section (63), the usual layouts (39 and 4), index 1,
// and the leaderboard as its scroll.
constexpr uint32_t kOpenLeaderboardKind = 12;

// Whether a list item's leaderboard (its unit's data) is unranked (its board's tag 1).
bool IsUnranked(const uiXuiListItem_s* item) {
  const uint32_t board = uiXuiListItemGetHyperUnit(item)->data.word;
  return support::supportPinataLeaderboardsGetBoards()[board].tag == kUnrankedTag;
}

// The list of the menu's list handle.
Ingame_Journal_LeaderboardMenu_List_s* ListOf(const Ingame_Journal_LeaderboardMenu_s* self) {
  return Ingame_Journal_LeaderboardMenu_List__GetObjectFromHandle(self->list);
}

// The list disabled for good and the menu marked closing.
void DisableList(Ingame_Journal_LeaderboardMenu_s* self) {
  uiXuiControlSetEnable(ListOf(self)->hyper.list.handle, 0);
  self->closing = 1;
}

// The journal closed from the menu.
void CloseJournal(Ingame_Journal_LeaderboardMenu_s* self) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityJournal, 0);
  uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
}

// The selected leaderboard's page opened (a 686 message to the journal). Returns whether a live item was selected.
bool OpenSelected(Ingame_Journal_LeaderboardMenu_s* self) {
  const uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&ListOf(self)->hyper.list);
  if (item == nullptr || item->enable == 0) {
    return false;
  }
  const uint32_t leaderboard = uiXuiListItemGetHyperUnit(item)->data.word;
  support::supportPinataMsgJournalOpen_s open{};
  obj::objMsgInit(&open.head, kMsgOpenPage);
  open.kind = kOpenLeaderboardKind;
  open.item = 63;
  open.layout12 = 39;
  open.layout16 = 4;
  open.avatar = nullptr;
  open.index = 1;
  open.topItem = 0;
  open.scroll = leaderboard;
  support::_meSendMessageToJournal(&open.head);
  return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Ingame_Journal_LeaderboardMenu_List
// ---------------------------------------------------------------------------------------------------------------------

// The list's vtable (vtbl_Ingame_Journal_LeaderboardMenu_List 0x82154930): the hyper list's with the journal lists'
// message map, its deleting destructor, the count the frontend options list shares and its unit filler.
const uiXuiHyperListFuncs_s* Ingame_Journal_LeaderboardMenu_ListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = Ingame_Journal_LeaderboardMenu_List__ScalarDeletingDestructor;
    funcs->list.getItemCount = FrontendOptionsListItems__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return Ingame_Journal_LeaderboardMenu_List___MeInitHyperListUnit(static_cast<Ingame_Journal_LeaderboardMenu_List_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalEntryOptionList::DispatchMessageMap(this, msg) (the folded message map every journal list shares): an item
// count query (2012 asking for every item, its data's first word 0) answered with the list's item count; the rest goes
// to XuiClassList_c.
int32_t Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmGetItemCountAll) {
    int32_t* data = static_cast<int32_t*>(msg->data.get());
    if (data[0] == 0) {
      data[1] = static_cast<int32_t>(static_cast<uiXuiList_s*>(self)->items->listSize);
      msg->handled = 1;
      return 0;
    }
  }
  return XuiClassList_c__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_825BF250, Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap);

// The same message map under the name the other lists' tables give it (the party map's country list, the avatar
// info's and the competition leaderboard's lists): one function in the original.
int32_t JournalEntryOptionList__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  return Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap(self, msg);
}

// Ingame_Journal_LeaderboardMenu_List::GetObjectFromHandle(handle): the list object of a handle.
Ingame_Journal_LeaderboardMenu_List_s* Ingame_Journal_LeaderboardMenu_List__GetObjectFromHandle(uiXuiHandle handle) {
  return ObjectOfClass<Ingame_Journal_LeaderboardMenu_List_s>(handle, kNameMenuList, kNameXuiList);
}
DETIP_NATIVE(sub_8260F1C8, Ingame_Journal_LeaderboardMenu_List__GetObjectFromHandle);

// Ingame_Journal_LeaderboardMenu_List::CreateInstance(hObj, out): a new list with its entry visual's name, counting the
// leaderboards it lists. S_OK, or E_OUTOFMEMORY.
int32_t Ingame_Journal_LeaderboardMenu_List__CreateInstance(uiXuiHandle object, void** out) {
  Ingame_Journal_LeaderboardMenu_List_s* list = NewSceneInstance<Ingame_Journal_LeaderboardMenu_List_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &Ingame_Journal_LeaderboardMenu_ListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, kEntryVisual, kHyperListEntryNameChars - 1);
  uint32_t shown = 0;
  for (uint32_t board = 0; board < support::kLeaderboardBoards; ++board) {
    if (support::supportPinataLeaderboardsIsBoardAvailable(board) != 0) {
      ++shown;
    }
  }
  list->shown = shown;
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_8260F240, Ingame_Journal_LeaderboardMenu_List__CreateInstance);

// The list's scalar deleting destructor (this, flags): none listed, back to an XuiClassList_c, its item block freed,
// then the list freed when bit 0 of flags is set. Returns the list.
void* Ingame_Journal_LeaderboardMenu_List__ScalarDeletingDestructor(void* self, uint32_t flags) {
  Ingame_Journal_LeaderboardMenu_List_s* list = static_cast<Ingame_Journal_LeaderboardMenu_List_s*>(self);
  list->shown = 0;
  list->hyper.list.vtable = XuiClassList_cGetFuncs();
  gl::glMemFree(list->hyper.list.items);
  list->hyper.list.items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8260F7E8, Ingame_Journal_LeaderboardMenu_List__ScalarDeletingDestructor);

// Ingame_Journal_LeaderboardMenu_List::_MeInitHyperListUnit(this, unit, item, index): the item of the index'th listed
// leaderboard: its name as html text, the unit standing for the leaderboard, with one link shown, and the item
// enabled. Returns 1.
uint32_t Ingame_Journal_LeaderboardMenu_List___MeInitHyperListUnit([[maybe_unused]] Ingame_Journal_LeaderboardMenu_List_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  int32_t leaderboard = -1;
  int32_t listed = -1;
  while (listed < static_cast<int32_t>(index)) {
    ++leaderboard;
    if (support::supportPinataLeaderboardsIsBoardAvailable(static_cast<uint32_t>(leaderboard)) != 0) {
      ++listed;
    }
  }
  const char16_t* name = support::supportPinataLeaderboardsGetName(static_cast<uint32_t>(leaderboard));
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, name, 0, 0, 8, 0);
  unit->data.word = static_cast<uint32_t>(leaderboard);
  item->enable = 1;
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = 0;
  link.data = 1;
  link.shown = 1;
  link.gameId.key = 0xFF;
  link.gameId.id = 0;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  if (static_cast<uint32_t>(unit->linkCount) < 1u) {
    unit->linkCount = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_8260F848, Ingame_Journal_LeaderboardMenu_List___MeInitHyperListUnit);

// ---------------------------------------------------------------------------------------------------------------------
// Ingame_Journal_LeaderboardMenu
// ---------------------------------------------------------------------------------------------------------------------

// The menu's vtable (vtbl_Ingame_Journal_LeaderboardMenu 0x82154890): XuiClass_Scene_Pinata's with the journal pages'
// message map, its init, destroy, tick and game message handler, and its selection change (+156).
const JournalPageFuncs_s* Ingame_Journal_LeaderboardMenuGetFuncs() {
  static const JournalPageFuncs_s* const table = [] {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return Ingame_Journal_LeaderboardMenu__OnInit(reinterpret_cast<Ingame_Journal_LeaderboardMenu_s*>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { Ingame_Journal_LeaderboardMenu__OnDestroy(reinterpret_cast<Ingame_Journal_LeaderboardMenu_s*>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { Ingame_Journal_LeaderboardMenu__OnTick(reinterpret_cast<Ingame_Journal_LeaderboardMenu_s*>(scene), seconds); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { Ingame_Journal_LeaderboardMenu__GameMessageHandler(reinterpret_cast<Ingame_Journal_LeaderboardMenu_s*>(scene), msg); };
    funcs->onNotifySelChanged = +[](uiXuiScene_s* scene, uiXuiHandle source, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t* handled) { return Ingame_Journal_LeaderboardMenu__OnNotifySelChanged(reinterpret_cast<Ingame_Journal_LeaderboardMenu_s*>(scene), source); };
    return funcs;
  }();
  return table;
}

// Ingame_Journal_LeaderboardMenu::CreateInstance(hObj, out): a new leaderboard menu (scene 58). S_OK, or E_OUTOFMEMORY.
int32_t Ingame_Journal_LeaderboardMenu__CreateInstance(uiXuiHandle object, void** out) {
  Ingame_Journal_LeaderboardMenu_s* menu = NewSceneInstance<Ingame_Journal_LeaderboardMenu_s>(out);
  if (menu == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&menu->base, kSceneLeaderboardMenu);
  menu->base.scene.vtable = &Ingame_Journal_LeaderboardMenuGetFuncs()->scene;
  menu->list = 0;
  menu->titleButton = 0;
  menu->cursorButton = 0;
  menu->page = nullptr;
  menu->closing = 0;
  return BindSceneInstance(&menu->base, object, out);
}
DETIP_NATIVE(sub_8260F140, Ingame_Journal_LeaderboardMenu__CreateInstance);

// Ingame_Journal_LeaderboardMenu::OnInit(this, init): the menu of the init's page: the cursor made (lit, hidden until the
// first selection), the list's items sorted and refreshed, its top and selection at the page's, the title set, the
// selection reported, the page counted open and the user focus given. Returns 1.
uint32_t Ingame_Journal_LeaderboardMenu__OnInit(Ingame_Journal_LeaderboardMenu_s* self, const JournalPageInit_s* init) {
  uiXuiScene_s* scene = &self->base.scene;
  self->page = init->page;
  uiXuiElementGetChildById(scene->handle, u"list_Leaderboards", &self->list);      // 0x82154850
  uiXuiElementGetChildById(scene->handle, u"button_Title", &self->titleButton);    // 0x82154874
  uiXuiElementGetChildById(scene->handle, u"button_Cursor", &self->cursorButton);  // 0x8214BEA4
  JournalCursor_s* memory = New<JournalCursor_s>();
  JournalCursor_s* cursor = memory != nullptr ? JournalCursor__JournalCursor(memory, self->cursorButton, nullptr) : nullptr;
  self->cursor = cursor;
  cursor->lit = 1;
  cursor->wantedOpacity = 1.0f;
  uiXuiElementSetShow(self->cursorButton, 0);
  self->cursorHidden = 1;
  Ingame_Journal_LeaderboardMenu_List_s* list = ListOf(self);
  ds::dsList_s* items = list->hyper.list.items;
  list->hyper.selectionChanged = Ingame_Journal_LeaderboardMenu_meSelectionChangeCallback;
  if (items->top.get() > items->base.get()) {
    crt::qsort(items->base, items->listSize, items->blockSize, Ingame_Journal_LeaderboardMenu__CompareItems);
  }
  const uiXuiHandle handle = list->hyper.list.handle;
  const int32_t count = static_cast<int32_t>(list->hyper.list.items->listSize);
  for (int32_t index = 0; index < count; ++index) {
    XuiListSetItemEnable(handle, index, XuiListIsItemEnabled(handle, index));
    XuiListSetItemCheck(handle, index, XuiListIsItemChecked(handle, index));
  }
  XuiContainerSetTopItem(handle, self->page->selection);
  XuiContainerSetCurSel(handle, self->page->selection);
  XuiClass_Scene_Pinata__GetTextForElement(&self->base, uiTextBuffer(), kUiTextBufferSize, &self->titleButton, nullptr);
  uiSetText(self->titleButton, uiTextBuffer());
  uint32_t handled = 0;
  reinterpret_cast<const JournalPageFuncs_s*>(scene->vtable.get())->onNotifySelChanged(scene, self->list, 0, &handled);
  uiStateRaiseOpenCounts(kOpenCountJournal);
  uiXuiElementInitUserFocus(scene->handle, scene->user);
  return 1;
}
DETIP_NATIVE(sub_8260F300, Ingame_Journal_LeaderboardMenu__OnInit);

// Ingame_Journal_LeaderboardMenu::OnDestroy(this): the default menu actions back, the cursor deleted.
void Ingame_Journal_LeaderboardMenu__OnDestroy(Ingame_Journal_LeaderboardMenu_s* self) {
  uiGameSetDefaultInMenuCanDos();
  Delete(self->cursor.get());
  self->cursor = nullptr;
}
DETIP_NATIVE(sub_8260F518, Ingame_Journal_LeaderboardMenu__OnDestroy);

// Ingame_Journal_LeaderboardMenu::OnTick(this, seconds): once the leaderboards can not show the list is disabled and
// the journal closed (only the first time), then the cursor ticks.
void Ingame_Journal_LeaderboardMenu__OnTick(Ingame_Journal_LeaderboardMenu_s* self, float seconds) {
  if (support::supportPinataLeaderboardsCanShow() == 0 && self->closing == 0) {
    DisableList(self);
    CloseJournal(self);
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_8260F558, Ingame_Journal_LeaderboardMenu__OnTick);

// Ingame_Journal_LeaderboardMenu::GameMessageHandler(this, msg): an action on its way (294) of 80 to 82 disables the list
// and marks the menu closing (the message answered); an action (295): 80 opens the selected leaderboard, 81 navigates
// back, 82 closes the journal (each answered); then the scene's handling.
void Ingame_Journal_LeaderboardMenu__GameMessageHandler(Ingame_Journal_LeaderboardMenu_s* self, obj::objMsg_s* msg) {
  support::supportPinataMsgAction_s* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  if (msg->id == kMsgActionPre) {
    if (action->action != nullptr) {
      const uint32_t id = action->action->action;
      if (id >= kActionOpen && id <= kActionClose) {
        DisableList(self);
      }
    }
    action->answer = 1;
  } else if (msg->id == kMsgAction && action->action != nullptr) {
    const uint32_t id = action->action->action;
    if (id == kActionOpen) {
      if (OpenSelected(self)) {
        action->answer = 1;
      }
    } else if (id == kActionBack) {
      support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
      action->answer = 1;
    } else if (id == kActionClose) {
      CloseJournal(self);
      action->answer = 1;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_8260F5F0, Ingame_Journal_LeaderboardMenu__GameMessageHandler);

// Ingame_Journal_LeaderboardMenu::OnNotifySelChanged(this, source) (name proposed): a selection change of the list,
// once the scene's init has answered, kept as the page's selection. Returns 0.
uint32_t Ingame_Journal_LeaderboardMenu__OnNotifySelChanged(Ingame_Journal_LeaderboardMenu_s* self, uiXuiHandle source) {
  if (self->base.scene.resultOk != 0 && source == self->list) {
    const int32_t selection = XuiContainerGetCurSel(self->list);
    if (selection != -1) {
      self->page->selection = selection;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8260F770, Ingame_Journal_LeaderboardMenu__OnNotifySelChanged);

// Ingame_Journal_LeaderboardMenu_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the menu
// that owns the list sends its cursor to the new selection (lit, at full opacity) and shows it the first time.
void Ingame_Journal_LeaderboardMenu_meSelectionChangeCallback(uiXuiHandle list, [[maybe_unused]] uiXuiListItem_s* item, [[maybe_unused]] uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  Ingame_Journal_LeaderboardMenu_s* menu = ObjectOfClass<Ingame_Journal_LeaderboardMenu_s>(parent, kNameMenu, kNameXuiScene);
  JournalCursor_s* cursor = menu->cursor;
  if (cursor == nullptr) {
    return;
  }
  JournalCursor__SetWanted(cursor, 0, 1, position, width, height, rotation, 1.0f, 1, static_cast<uint32_t>(menu->cursorHidden), 1);
  uiXuiElementSetShow(menu->cursorButton, 1);
  menu->cursorHidden = 0;
}
DETIP_NATIVE(sub_8260F928, Ingame_Journal_LeaderboardMenu_meSelectionChangeCallback);

// The menu's qsort compare of two list items: the unranked leaderboards before the ranked ones, the rest by their names
// (a wide string compare of at most 2048 characters). Two unranked ones are equal.
int32_t Ingame_Journal_LeaderboardMenu__CompareItems(const void* a, const void* b) {
  const uiXuiListItem_s* itemA = static_cast<const uiXuiListItem_s*>(a);
  const uiXuiListItem_s* itemB = static_cast<const uiXuiListItem_s*>(b);
  const char16_t* textA = uiXuiHtmlTextGetText(itemA->slots[0].text);
  const char16_t* textB = uiXuiHtmlTextGetText(itemB->slots[0].text);
  if (IsUnranked(itemA)) {
    return IsUnranked(itemB) ? 0 : -1;
  }
  if (IsUnranked(itemB)) {
    return 1;
  }
  for (uint32_t i = 0; i < kCompareLength; ++i) {
    const uint32_t charA = textA[i];
    const uint32_t charB = textB[i];
    if (charA != charB) {
      const int32_t difference = static_cast<int32_t>(charA - charB);
      if (difference > 0) {
        return 1;
      }
      return difference < 0 ? -1 : 0;
    }
    if (charA == 0) {
      return 0;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8260FA20, Ingame_Journal_LeaderboardMenu__CompareItems);

// uiXuiIngameJournalLeaderboardMenuRegisterClasses(): the menu (an XuiScene) and its list (an XuiList) registered.
void uiXuiIngameJournalLeaderboardMenuRegisterClasses() {
  RegisterSceneClass(kNameMenu, Ingame_Journal_LeaderboardMenu__CreateInstance);
  RegisterListClass(kNameMenuList, Ingame_Journal_LeaderboardMenu_List__CreateInstance);
}
DETIP_NATIVE(sub_8260FB10, uiXuiIngameJournalLeaderboardMenuRegisterClasses);

}  // namespace detip::native::ui

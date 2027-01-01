// ui_xui_ingame_journal_leaderboarddisplay, native: the journal's leaderboard display (three and four column pages): a
// list of a leaderboard's rows viewed as the top ten, around the player or among friends.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboard_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboarddisplay.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneDisplay3 = 59;
constexpr int32_t kSceneDisplay4 = 60;
constexpr const char16_t* kNameDisplayList = u"Ingame_Journal_LeaderboardDisplay_List";  // 0x821544C0
constexpr const char16_t* kNameXuiList = u"XuiList";                                     // 0x82127F9C

constexpr uint32_t kMsgActionPre = 294;
constexpr uint32_t kMsgAction = 295;
constexpr uint32_t kActionNone = 220;
constexpr uint32_t kActionTop10 = 2;
constexpr uint32_t kActionMe = 80;
constexpr uint32_t kActionBack = 81;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kActionGamerCard = 88;
constexpr uint32_t kActionFriends = 145;
constexpr uint32_t kActionSwitch = 148;
constexpr uint32_t kActionSwitchFromAnimal = 149;
constexpr uint32_t kAbilityJournal = 194;

constexpr uint32_t kTabView = 3;
constexpr uint32_t kTabSwitch = 2;
constexpr uint32_t kOpenCountJournal = 128;

constexpr int32_t kNoRead = -1;
constexpr int32_t kSignedInOnline = 2;
constexpr int32_t kFriendsReady = 2;
constexpr uint32_t kMaxFriends = 101;
constexpr uint32_t kWindowRows = 20;
constexpr uint32_t kKindByXuids = 0;
constexpr uint32_t kKindByRank = 2;
constexpr int32_t kUnrankedTag = 1;

constexpr float kIdle = -1.0f;  // 0x820F5ABC, the change time once the rows were asked for

constexpr const char16_t* kIdHeadingView = u"button_HeadingView";  // 0x821545F8
constexpr const char* kTitleGroup = "leaderboard_title";            // 0x8213F024

// The title of a view from the leaderboards' loc text, null while the text is not there (its aid not yet "aid_").
const char16_t* ViewTitle(const char* key) {
  const char* aid = support::supportPinataLeaderboardsGetTextAid();
  if (std::memcmp(aid, "aid_", 4) != 0) {
    return nullptr;
  }
  return uiLocTextGetText(aid, kTitleGroup, key);
}

support::supportPinataLeaderboardReads_s* Reads() {
  return support::supportPinataLeaderboardsGetReads();
}

// The friends read of a number (its slot is the number's remainder by 2): the slot when it still holds that read, -1
// else.
int32_t FriendsReadSlot(int32_t read) {
  const int32_t slot = read % 2;
  return static_cast<int32_t>(Reads()->requests[slot].number) == read ? slot : -1;
}

// The column type of a leaderboard's column.
uint32_t ColumnType(uint32_t board, uint32_t column) {
  return static_cast<uint32_t>(support::supportPinataLeaderboardsGetColumns()[board].types[column]);
}

// The rows of a request's read for a leaderboard's view (XUSER_STATS_VIEW): the rows it read (`total` false) or the
// leaderboard's rows in all (true, its +4); 0 without results.
uint32_t ReadRows(support::supportPinataLeaderboardRequest_s* request, uint32_t board, bool total) {
  const leaderboard::leaderboardResults_s* results = leaderboard::meGetLeaderboardResults(&request->read, support::supportPinataLeaderboardsGetBoards()[board].viewId);
  if (results == nullptr) {
    return 0;
  }
  return total ? results->totalRows : results->rowCount;
}

// A request taken for the next read: the last request's number moved on and given to it.
void TakeRequest(support::supportPinataLeaderboardRequest_s* request) {
  request->taken = 1;
  const uint32_t number = Reads()->lastRequest + 1;
  Reads()->lastRequest = number;
  request->number = number;
}

// OnTick's friends view: once the friends list is read a friends read is asked for up to 101 of them (when none is
// shown), and the rows are those that read got once it is done. A read whose slot was taken over is dropped and the
// selection placed again. Returns the rows.
uint32_t FriendsViewRows(Ingame_Journal_LeaderboardDisplay_List_s* self, uint64_t* xuids) {
  live::liveFriendsList_s* friends = self->friends;
  if (live::liveFriendsListGetState(friends) != kFriendsReady) {
    return 0;
  }
  uint32_t count = live::liveFriendsListGetCount(friends);
  if (self->friendsRead == kNoRead && count != 0) {
    count = std::min(count, kMaxFriends);
    for (uint32_t i = 0; i < count; ++i) {
      xuids[i] = live::liveFriendsListGetXuid(friends, i);
    }
    self->friendsRead = static_cast<int32_t>(support::supportPinataLeaderboardsRequestRead(static_cast<int32_t>(self->board), count, xuids));
  }
  const int32_t read = self->friendsRead;
  if (read == kNoRead) {
    return 0;
  }
  support::supportPinataLeaderboardRequest_s* request = &Reads()->requests[read % 2];
  if (static_cast<int32_t>(request->number) != read) {
    self->friendsRead = kNoRead;
    self->moved = 1;
    return 0;
  }
  uint32_t rows = 0;
  if (request->read.state == leaderboard::kReadDone) {
    rows = ReadRows(request, static_cast<uint32_t>(request->board), false);
  }
  self->moved = 0;
  return rows;
}

// OnTick's other views: once the change time has passed (and is not idle) the rows around the selection are asked for:
// a read by rank of the window the leaderboards give, set up when its slot is free, and the change time goes idle. The
// rows are the leaderboard's from the first read of it that is done. Returns the rows.
uint32_t BoardViewRows(Ingame_Journal_LeaderboardDisplay_List_s* self) {
  const uiXuiHandle handle = self->list.handle;
  const float changed = self->changed;
  if (changed < app::appGetGameSeconds()) {
    if (changed != kIdle && XuiContainerGetCurSel(handle) != -1) {
      const int32_t row = XuiContainerGetCurSel(handle);
      const uint32_t board = self->board;
      uint32_t first = 0;
      uint32_t last = 0;
      if (support::supportPinataLeaderboardsGetRankWindow(static_cast<int32_t>(board), kWindowRows, static_cast<uint32_t>(row) + 1, &first, &last) == 0) {
        support::supportPinataLeaderboardRequest_s* request = &Reads()->requests[(Reads()->lastRequest - 1u) & 1u];
        if (request->taken == 0) {
          leaderboard::leaderboardReadClear(&request->read);
          request->board = static_cast<int32_t>(board);
          request->kind = kKindByRank;
          request->pivotRank = first;  // the window's first rank
          request->rows = last - first + 1;
          TakeRequest(request);
        }
      }
      self->changed = kIdle;
    }
  }
  const uint32_t board = self->board;
  uint32_t rows = 0;
  for (support::supportPinataLeaderboardRequest_s& request : Reads()->requests) {
    if (static_cast<uint32_t>(request.board) == board && request.read.state == leaderboard::kReadDone) {
      rows = ReadRows(&request, board, true);
      break;
    }
  }
  self->moved = 0;
  return rows;
}

// The list's selection and top item set to a row, with the change time now.
void PlaceSelection(Ingame_Journal_LeaderboardDisplay_List_s* list, int32_t row) {
  XuiContainerSetCurSel(list->list.handle, row);
  XuiContainerSetTopItem(list->list.handle, row);
}

// The view heading set to a view's title.
void SetViewHeading(Ingame_Journal_LeaderboardDisplay_s* self, const char* key) {
  uiXuiHandle heading = 0;
  uiXuiElementGetChildById(self->base.scene.handle, kIdHeadingView, &heading);
  uiSetText(heading, ViewTitle(key));
}

// A tab entry of the scene's tab strip set (the scene as the garden's tab scene).
void SetTab(Ingame_Journal_LeaderboardDisplay_s* self, uint32_t entry, int32_t value) {
  garden::meSetTabEntryValue(reinterpret_cast<garden::gardenTabScene_s*>(self), entry, value);
}

// The two leaderboard switches: the list shows the leaderboard `next` finds from the current one's tag, at its first
// row, with the headings of a third and fourth column when it has them, and the switch tab set to `tab`.
void SwitchLeaderboard(Ingame_Journal_LeaderboardDisplay_s* self, uint32_t (*next)(int32_t), int32_t tab) {
  uiXuiHandle column3 = 0;
  uiXuiHandle column4 = 0;
  Ingame_Journal_LeaderboardDisplay_List_s* list = self->list;
  list->board = next(support::supportPinataLeaderboardsGetBoards()[list->board].tag);
  list->friendsRead = kNoRead;
  list->changed = app::appGetGameSeconds();
  PlaceSelection(list, 0);
  list->changed = app::appGetGameSeconds();
  list->moved = 1;
  const uint32_t board = self->list->board;
  if (support::supportPinataLeaderboardsGetColumns()[board].count >= 3) {
    uiXuiElementGetChildById(self->base.scene.handle, u"button_HeadingColumn3", &column3);  // 0x82154678
    uiSetText(column3, support::supportPinataLeaderboardsGetColumnName(self->list->board, 2));
  }
  if (support::supportPinataLeaderboardsGetColumns()[self->list->board].count >= 4) {
    uiXuiElementGetChildById(self->base.scene.handle, u"button_HeadingColumn4", &column4);  // 0x821546A4
    uiSetText(column4, support::supportPinataLeaderboardsGetColumnName(self->list->board, 3));
  }
  SetTab(self, kTabSwitch, tab);
}

// The CreateInstance of the three and four column displays: a new display of the scene id.
int32_t CreateDisplay(uiXuiHandle object, void** out, int32_t sceneId) {
  Ingame_Journal_LeaderboardDisplay_s* display = NewSceneInstance<Ingame_Journal_LeaderboardDisplay_s>(out);
  if (display == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&display->base, sceneId);
  display->listHandle = 0;
  display->page = nullptr;
  display->closing = 0;
  display->base.scene.vtable = Ingame_Journal_LeaderboardDisplayGetFuncs();
  return BindSceneInstance(&display->base, object, out);
}

// The rows list disabled for good and the display marked closing.
void DisableRows(Ingame_Journal_LeaderboardDisplay_s* self) {
  Ingame_Journal_LeaderboardDisplay_List_s* rows = Ingame_Journal_LeaderboardDisplay_List__GetObjectFromHandle(self->listHandle);
  uiXuiControlSetEnable(rows->list.handle, 0);
  self->closing = 1;
}

// The journal closed from the display.
void CloseJournal(Ingame_Journal_LeaderboardDisplay_s* self) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityJournal, 0);
  uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Ingame_Journal_LeaderboardDisplay_List
// ---------------------------------------------------------------------------------------------------------------------

// The list's vtable (vtbl_Ingame_Journal_LeaderboardDisplay_List 0x821546D0): XuiClassBasicList_c's with its init,
// tick, deleting destructor, count, selection and text.
const uiXuiBasicListFuncs_s* Ingame_Journal_LeaderboardDisplay_ListGetFuncs() {
  static const uiXuiBasicListFuncs_s* const table = [] {
    uiXuiBasicListFuncs_s* funcs = New<uiXuiBasicListFuncs_s>();
    *funcs = *XuiClassBasicList_cGetFuncs();
    funcs->onInit = +[](void* self) { Ingame_Journal_LeaderboardDisplay_List__OnInit(static_cast<Ingame_Journal_LeaderboardDisplay_List_s*>(self)); };
    funcs->onTick = +[](void* self) { Ingame_Journal_LeaderboardDisplay_List__OnTick(static_cast<Ingame_Journal_LeaderboardDisplay_List_s*>(self)); };
    funcs->deletingDestructor = Ingame_Journal_LeaderboardDisplay_List__scalar_deleting_dtor;
    funcs->getItemCount = +[](void* self) { return Ingame_Journal_LeaderboardDisplay_List__GetItemCount(static_cast<Ingame_Journal_LeaderboardDisplay_List_s*>(self)); };
    // The original's OnSetCurrentSelection returns what its last instruction leaves in r3, which the list never reads.
    funcs->onSetCurSel = +[](void* self, [[maybe_unused]] uint32_t value) {
      Ingame_Journal_LeaderboardDisplay_List__OnSetCurrentSelection(static_cast<Ingame_Journal_LeaderboardDisplay_List_s*>(self));
      return 0;
    };
    funcs->getSourceText = +[](void* self, Ptr<const void>* text, uint32_t item, uint32_t index) { return static_cast<int32_t>(Ingame_Journal_LeaderboardDisplay_List__GetText(static_cast<Ingame_Journal_LeaderboardDisplay_List_s*>(self), text, item, index)); };
    return funcs;
  }();
  return table;
}

// Ingame_Journal_LeaderboardDisplay_List::GetObjectFromHandle(handle): the list object of a handle.
Ingame_Journal_LeaderboardDisplay_List_s* Ingame_Journal_LeaderboardDisplay_List__GetObjectFromHandle(uiXuiHandle handle) {
  return ObjectOfClass<Ingame_Journal_LeaderboardDisplay_List_s>(handle, kNameDisplayList, kNameXuiList);
}
DETIP_NATIVE(sub_8260D828, Ingame_Journal_LeaderboardDisplay_List__GetObjectFromHandle);

// Ingame_Journal_LeaderboardDisplay_List::CreateInstance(hObj, out): a new list, no friends read, its change time
// idle. S_OK, or E_OUTOFMEMORY.
int32_t Ingame_Journal_LeaderboardDisplay_List__CreateInstance(uiXuiHandle object, void** out) {
  Ingame_Journal_LeaderboardDisplay_List_s* list = NewSceneInstance<Ingame_Journal_LeaderboardDisplay_List_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  list->list.handle = 0;
  list->list.locked = 0;
  list->count = 0;
  list->friends = nullptr;
  list->moved = 0;
  list->list.vtable = Ingame_Journal_LeaderboardDisplay_ListGetFuncs();
  list->friendsRead = kNoRead;
  list->changed = kIdle;
  list->list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_8260D8A0, Ingame_Journal_LeaderboardDisplay_List__CreateInstance);

// Ingame_Journal_LeaderboardDisplay_List::scalar_deleting_dtor(this, flags): destroyed, freed when bit 0 of flags is
// set. Returns this.
void* Ingame_Journal_LeaderboardDisplay_List__scalar_deleting_dtor(void* self, uint32_t flags) {
  Ingame_Journal_LeaderboardDisplay_List__dtor(static_cast<Ingame_Journal_LeaderboardDisplay_List_s*>(self));
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8260E358, Ingame_Journal_LeaderboardDisplay_List__scalar_deleting_dtor);

// Ingame_Journal_LeaderboardDisplay_List::~Ingame_Journal_LeaderboardDisplay_List(this): the friends list released,
// back to an XuiClassBasicList_c.
void Ingame_Journal_LeaderboardDisplay_List__dtor(Ingame_Journal_LeaderboardDisplay_List_s* self) {
  self->list.vtable = Ingame_Journal_LeaderboardDisplay_ListGetFuncs();
  if (self->friends != nullptr) {
    live::liveFriendsListRelease(self->friends);
    self->friends = nullptr;
  }
  self->list.vtable = XuiClassBasicList_cGetFuncs();
}
DETIP_NATIVE(sub_8260E3B0, Ingame_Journal_LeaderboardDisplay_List__dtor);

// Ingame_Journal_LeaderboardDisplay_List::_MeGetSelectedRowData(this, out) (name proposed): the xuid of the selected
// row once the selection is placed: of the friends read in the friends view (while that read is still there), of the
// leaderboard otherwise. Returns what the row lookup answers, 0 when there is no row.
uint32_t Ingame_Journal_LeaderboardDisplay_List___MeGetSelectedRowData(Ingame_Journal_LeaderboardDisplay_List_s* self, uint64_t* out) {
  if (self->moved != 0) {
    return 0;
  }
  const int32_t row = XuiContainerGetCurSel(self->list.handle);
  if (row == -1) {
    return 0;
  }
  if (self->view == kLeaderboardViewFriends) {
    const int32_t read = self->friendsRead;
    if (read == kNoRead || FriendsReadSlot(read) == -1) {
      return 0;
    }
    return support::supportPinataLeaderboardsGetRowXuid(static_cast<uint32_t>(read % 2), static_cast<uint32_t>(row), out);
  }
  return support::supportPinataLeaderboardsFindRowXuid(self->board, static_cast<uint32_t>(row) + 1, out);
}
DETIP_NATIVE(sub_8260E988, Ingame_Journal_LeaderboardDisplay_List___MeGetSelectedRowData);

// Ingame_Journal_LeaderboardDisplay_List::OnInit(this): the friends list made (the guest takes it from the process heap)
// and set up for the ui's user, and the change time set to now.
void Ingame_Journal_LeaderboardDisplay_List__OnInit(Ingame_Journal_LeaderboardDisplay_List_s* self) {
  const uint32_t user = uiSystemInstGetUserIndex();
  live::liveFriendsList_s* friends = live::liveFriendsListAllocate();
  self->friends = friends;
  live::liveFriendsListSetup(friends, user, 1);
  self->changed = app::appGetGameSeconds();
}
DETIP_NATIVE(sub_8260EA58, Ingame_Journal_LeaderboardDisplay_List__OnInit);

// Ingame_Journal_LeaderboardDisplay_List::OnTick(this): the friends list ticked and the list grown or shrunk to the rows
// of its view; around the player the selection goes to the player's row, and a list that had no rows takes the focus
// for its scene's user while it is enabled.
void Ingame_Journal_LeaderboardDisplay_List__OnTick(Ingame_Journal_LeaderboardDisplay_List_s* self) {
  uint64_t xuids[kMaxFriends];
  live::liveFriendsListTick(self->friends);
  const uint32_t rows = self->view == kLeaderboardViewFriends ? FriendsViewRows(self, xuids) : BoardViewRows(self);
  const int32_t shown = self->count;
  if (shown == static_cast<int32_t>(rows)) {
    return;
  }
  const uiXuiHandle handle = self->list.handle;
  self->count = static_cast<int32_t>(rows);
  if (shown < static_cast<int32_t>(rows)) {
    XuiListInsertItems(handle, 0, static_cast<int32_t>(rows - static_cast<uint32_t>(shown)));
  }
  if (shown > static_cast<int32_t>(rows)) {
    XuiListDeleteItems(handle, 0, static_cast<int32_t>(static_cast<uint32_t>(shown) - rows));
  }
  if (self->view == kLeaderboardViewMe) {
    const uint32_t rank = Reads()->ranks[self->board];
    if (rank != 0) {
      PlaceSelection(self, static_cast<int32_t>(rank - 1));
    }
  }
  if (shown == 0 && uiXuiControlIsEnabled(handle) != 0) {
    uiXuiHandle parent = 0;
    uiXuiElementGetParent(handle, &parent);
    const uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(parent);
    uiXuiElementSetFocus(handle, scene->user);
  }
}
DETIP_NATIVE(sub_8260EAC8, Ingame_Journal_LeaderboardDisplay_List__OnTick);

// Ingame_Journal_LeaderboardDisplay_List::OnSetCurrentSelection(this): the change time set to a second from now.
void Ingame_Journal_LeaderboardDisplay_List__OnSetCurrentSelection(Ingame_Journal_LeaderboardDisplay_List_s* self) {
  self->changed = app::appGetGameSeconds() + 1.0f;
}
DETIP_NATIVE(sub_8260EE40, Ingame_Journal_LeaderboardDisplay_List__OnSetCurrentSelection);

// Ingame_Journal_LeaderboardDisplay_List::GetText(this, out, row, column): the text of a row's column: of the friends
// read in the friends view (a row of a friend, while the read is still there), of the leaderboard otherwise. Returns 1
// with the text in out, 0 when there is none.
uint32_t Ingame_Journal_LeaderboardDisplay_List__GetText(Ingame_Journal_LeaderboardDisplay_List_s* self, Ptr<const void>* out, uint32_t row, uint32_t column) {
  const char16_t* text = nullptr;
  if (self->view == kLeaderboardViewFriends) {
    const int32_t read = self->friendsRead;
    if (read == kNoRead || row >= live::liveFriendsListGetCount(self->friends) || FriendsReadSlot(read) == -1) {
      return 0;
    }
    const uint32_t slot = static_cast<uint32_t>(read % 2);
    const uint32_t board = static_cast<uint32_t>(Reads()->requests[slot].board);
    text = support::supportPinataLeaderboardsGetReadColumnText(slot, row, ColumnType(board, column));
  } else {
    const uint32_t board = self->board;
    text = support::supportPinataLeaderboardsFindRowText(board, row + 1, ColumnType(board, column));
  }
  if (text == nullptr) {
    return 0;
  }
  *out = text;
  return 1;
}
DETIP_NATIVE(sub_8260EE60, Ingame_Journal_LeaderboardDisplay_List__GetText);

// Ingame_Journal_LeaderboardDisplay_List::GetItemCount(this) (name proposed): the rows shown.
int32_t Ingame_Journal_LeaderboardDisplay_List__GetItemCount(Ingame_Journal_LeaderboardDisplay_List_s* self) {
  return self->count;
}
DETIP_NATIVE(sub_8260EF88, Ingame_Journal_LeaderboardDisplay_List__GetItemCount);

// ---------------------------------------------------------------------------------------------------------------------
// Ingame_Journal_LeaderboardDisplay
// ---------------------------------------------------------------------------------------------------------------------

// The displays' vtable (vtbl_Ingame_Journal_LeaderboardDisplay3 0x82154728, the four column one's too):
// XuiClass_Scene_Pinata's with its init, destroy, tick and game message handler.
const uiXuiSceneFuncs_s* Ingame_Journal_LeaderboardDisplayGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return Ingame_Journal_LeaderboardDisplay__OnInit(reinterpret_cast<Ingame_Journal_LeaderboardDisplay_s*>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { Ingame_Journal_LeaderboardDisplay__OnDestroy(reinterpret_cast<Ingame_Journal_LeaderboardDisplay_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { Ingame_Journal_LeaderboardDisplay__OnTick(reinterpret_cast<Ingame_Journal_LeaderboardDisplay_s*>(scene), seconds); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { Ingame_Journal_LeaderboardDisplay__GameMessageHandler(reinterpret_cast<Ingame_Journal_LeaderboardDisplay_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// Ingame_Journal_LeaderboardDisplay3::CreateInstance(hObj, out): a three column display (scene 59).
int32_t Ingame_Journal_LeaderboardDisplay3__CreateInstance(uiXuiHandle object, void** out) {
  return CreateDisplay(object, out, kSceneDisplay3);
}
DETIP_NATIVE(sub_8260D938, Ingame_Journal_LeaderboardDisplay3__CreateInstance);

// Ingame_Journal_LeaderboardDisplay4::CreateInstance(hObj, out): a four column display (scene 60).
int32_t Ingame_Journal_LeaderboardDisplay4__CreateInstance(uiXuiHandle object, void** out) {
  return CreateDisplay(object, out, kSceneDisplay4);
}
DETIP_NATIVE(sub_8260D9B8, Ingame_Journal_LeaderboardDisplay4__CreateInstance);

// Ingame_Journal_LeaderboardDisplay::OnTick(this, seconds): the gamer card ability (88) while the local user is signed
// in online and the selected row has a player (in the friends view only once the friends list is read); once the
// leaderboards can not show the list is disabled and the journal closed, only the first time.
void Ingame_Journal_LeaderboardDisplay__OnTick(Ingame_Journal_LeaderboardDisplay_s* self, [[maybe_unused]] float seconds) {
  Ingame_Journal_LeaderboardDisplay_List_s* list = self->list;
  const int32_t user = live::liveGetLocalUserGroup();
  uint32_t on = 0;
  if (user != -1 && live::liveUserGroupGetSigninState(user) == kSignedInOnline) {
    if (list->view != kLeaderboardViewFriends || live::liveFriendsListGetState(list->friends) == kFriendsReady) {
      uint64_t xuid = 0;
      on = Ingame_Journal_LeaderboardDisplay_List___MeGetSelectedRowData(list, &xuid);
    }
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionGamerCard, on);
  if (support::supportPinataLeaderboardsCanShow() == 0 && self->closing == 0) {
    DisableRows(self);
    CloseJournal(self);
  }
}
DETIP_NATIVE(sub_8260DDA0, Ingame_Journal_LeaderboardDisplay__OnTick);

// Ingame_Journal_LeaderboardDisplay::OnDestroy(this): the default menu actions back, and both requests whose reads are
// under way (states 1 to 3) cleared and given up.
void Ingame_Journal_LeaderboardDisplay__OnDestroy([[maybe_unused]] Ingame_Journal_LeaderboardDisplay_s* self) {
  uiGameSetDefaultInMenuCanDos();
  for (support::supportPinataLeaderboardRequest_s& request : Reads()->requests) {
    const int32_t state = request.read.state;
    if (state > 0 && state <= 3) {
      leaderboard::leaderboardReadClear(&request.read);
      request.started = 0;
      request.taken = 0;
      request.number = static_cast<uint32_t>(kNoRead);
    }
  }
}
DETIP_NATIVE(sub_8260DE98, Ingame_Journal_LeaderboardDisplay__OnDestroy);

// Ingame_Journal_LeaderboardDisplay::_MeSetViewTop10(this): the top ten view: the list at its first row, the title and
// the view tab (80 while the player has a rank on the leaderboard, else 145).
void Ingame_Journal_LeaderboardDisplay___MeSetViewTop10(Ingame_Journal_LeaderboardDisplay_s* self) {
  Ingame_Journal_LeaderboardDisplay_List_s* list = self->list;
  PlaceSelection(list, 0);
  list->moved = 1;
  list->changed = app::appGetGameSeconds();
  self->list->view = kLeaderboardViewTop10;
  SetViewHeading(self, "CurrentView_Top10");  // 0x8213F04C
  const uint32_t rank = Reads()->ranks[self->list->board];
  SetTab(self, kTabView, rank != 0 ? static_cast<int32_t>(kActionMe) : static_cast<int32_t>(kActionFriends));
}
DETIP_NATIVE(sub_8260E408, Ingame_Journal_LeaderboardDisplay___MeSetViewTop10);

// Ingame_Journal_LeaderboardDisplay::_MeSetViewMe(this): with the player ranked on the leaderboard, the view around the
// player: the list at the player's row, the title and the view tab (145).
void Ingame_Journal_LeaderboardDisplay___MeSetViewMe(Ingame_Journal_LeaderboardDisplay_s* self) {
  Ingame_Journal_LeaderboardDisplay_List_s* list = self->list;
  const uint32_t rank = Reads()->ranks[list->board];
  if (rank == 0) {
    return;
  }
  list->changed = app::appGetGameSeconds();
  PlaceSelection(list, static_cast<int32_t>(rank - 1));
  list->moved = 1;
  self->list->view = kLeaderboardViewMe;
  SetViewHeading(self, "CurrentView_Me");  // 0x8213F060
  SetTab(self, kTabView, static_cast<int32_t>(kActionFriends));
}
DETIP_NATIVE(sub_8260E508, Ingame_Journal_LeaderboardDisplay___MeSetViewMe);

// Ingame_Journal_LeaderboardDisplay::_MeSetViewFriends(this): the friends view: no friends read yet, the list at its
// first row, the title and the view tab (2).
void Ingame_Journal_LeaderboardDisplay___MeSetViewFriends(Ingame_Journal_LeaderboardDisplay_s* self) {
  Ingame_Journal_LeaderboardDisplay_List_s* list = self->list;
  list->friendsRead = kNoRead;
  list->changed = app::appGetGameSeconds();
  PlaceSelection(list, 0);
  list->changed = app::appGetGameSeconds();
  list->moved = 1;
  self->list->view = kLeaderboardViewFriends;
  SetViewHeading(self, "CurrentView_Friends");  // 0x8213F038
  SetTab(self, kTabView, static_cast<int32_t>(kActionTop10));
}
DETIP_NATIVE(sub_8260E610, Ingame_Journal_LeaderboardDisplay___MeSetViewFriends);

// Ingame_Journal_LeaderboardDisplay::_MeSwitchLeaderboard(this) (name proposed): to the leaderboard
// supportPinataLeaderboardsGetColumnCount finds from the board's tag (tab 149).
void Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboard(Ingame_Journal_LeaderboardDisplay_s* self) {
  SwitchLeaderboard(self, support::supportPinataLeaderboardsGetColumnCount, static_cast<int32_t>(kActionSwitchFromAnimal));
}
DETIP_NATIVE(sub_8260E6E8, Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboard);

// Ingame_Journal_LeaderboardDisplay::_MeSwitchLeaderboardFromAnimal(this) (name proposed): to the leaderboard of the
// animal (tab 148).
void Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboardFromAnimal(Ingame_Journal_LeaderboardDisplay_s* self) {
  SwitchLeaderboard(self, support::supportPinataLeaderboardsGetLeaderboardFromAnimal, static_cast<int32_t>(kActionSwitch));
}
DETIP_NATIVE(sub_8260E838, Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboardFromAnimal);

// uiXuiIngameJournalLeaderboardDisplayRegisterClasses(): the three and four column displays (XuiScenes) and their rows
// list (an XuiList) registered.
void uiXuiIngameJournalLeaderboardDisplayRegisterClasses() {
  RegisterSceneClass(u"Ingame_Journal_LeaderboardDisplay3", Ingame_Journal_LeaderboardDisplay3__CreateInstance);  // 0x82154510
  RegisterSceneClass(u"Ingame_Journal_LeaderboardDisplay4", Ingame_Journal_LeaderboardDisplay4__CreateInstance);  // 0x82154558
  RegisterListClass(kNameDisplayList, Ingame_Journal_LeaderboardDisplay_List__CreateInstance);
}
DETIP_NATIVE(sub_8260EF90, uiXuiIngameJournalLeaderboardDisplayRegisterClasses);

// Ingame_Journal_LeaderboardDisplay::OnInit(this, init): the display set up for the leaderboard of the journal page
// (its +44 word): the rows list found, the board's name, the view title and a heading per column, the scene's control
// navigation (vtable +100) run with nothing to go to, the rows list taking the board in the top ten view, the switch
// ability (148) while the board has another to switch to, a read of the local user's row asked for when its slot is
// free, and the page counted open. Returns 1.
uint32_t Ingame_Journal_LeaderboardDisplay__OnInit(Ingame_Journal_LeaderboardDisplay_s* self, const JournalPageInit_s* init) {
  static constexpr const char16_t* kColumnIds[] = {u"button_HeadingColumn1", u"button_HeadingColumn2", u"button_HeadingColumn3", u"button_HeadingColumn4"};  // 0x82154620 to 0x821546A4
  uiXuiScene_s* scene = &self->base.scene;
  JournalPage_s* page = JournalPageInitGetPage(init);
  const uint32_t board = JournalPageGetLeaderboard(page);
  self->page = page;
  uiXuiHandle title = 0;
  uiXuiHandle view = 0;
  uiXuiHandle columns[4] = {};
  uiXuiElementGetChildById(scene->handle, u"list_LeaderboardDisplay", &self->listHandle);  // 0x821545A0
  uiXuiElementGetChildById(scene->handle, u"button_HeadingTitle", &title);                // 0x821545D0
  uiSetText(title, support::supportPinataLeaderboardsGetName(board));
  uiXuiElementGetChildById(scene->handle, kIdHeadingView, &view);
  uiSetText(view, ViewTitle("CurrentView_Top10"));  // 0x8213F04C
  const support::supportPinataLeaderboardColumns_s& boardColumns = support::supportPinataLeaderboardsGetColumns()[board];
  for (uint32_t column = 0; column < support::kLeaderboardBoardColumns; ++column) {
    if (boardColumns.count < column + 1) {
      continue;
    }
    uiXuiElementGetChildById(scene->handle, kColumnIds[column], &columns[column]);
    uiSetText(columns[column], support::supportPinataLeaderboardsGetColumnName(board, column));
  }
  scene->vtable->onControlNavigate(scene, 0, 0);
  Ingame_Journal_LeaderboardDisplay_List_s* list = Ingame_Journal_LeaderboardDisplay_List__GetObjectFromHandle(self->listHandle);
  self->list = list;
  list->board = board;
  Ingame_Journal_LeaderboardDisplay___MeSetViewTop10(self);
  const int32_t tag = support::supportPinataLeaderboardsGetBoards()[board].tag;
  uint32_t canSwitch = 0;
  if (tag != kUnrankedTag) {
    canSwitch = support::supportPinataLeaderboardsGetColumnCount(tag) != support::kLeaderboardBoards ? 1u : 0u;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionSwitch, canSwitch);
  const int32_t user = live::liveGetLocalUserGroup();
  if (user != -1) {
    support::supportPinataLeaderboardRequest_s* request = &Reads()->requests[(Reads()->lastRequest - 1u) & 1u];
    const uint64_t xuid = live::liveUserGroupGetUserXuid(user);
    if (request->taken == 0) {
      leaderboard::leaderboardReadClear(&request->read);
      request->kind = kKindByXuids;
      request->board = static_cast<int32_t>(board);
      request->xuidCount = 1;
      request->xuids[0] = xuid;
      TakeRequest(request);
    }
  }
  uiStateRaiseOpenCounts(kOpenCountJournal);
  return 1;
}
DETIP_NATIVE(sub_8260DA38, Ingame_Journal_LeaderboardDisplay__OnInit);

// Ingame_Journal_LeaderboardDisplay::GameMessageHandler(this, msg): an action on its way (294) of back or close (81,
// 82) disables the rows list for good; an action (295): 2, 80 and 145 switch the view (top ten, around the player,
// friends), 148 and 149 switch the leaderboard, 81 navigates back, 82 closes the journal and 88 shows the selected
// row's gamer card. The message is answered for each but the switches; then the scene's handling.
void Ingame_Journal_LeaderboardDisplay__GameMessageHandler(Ingame_Journal_LeaderboardDisplay_s* self, obj::objMsg_s* msg) {
  support::supportPinataMsgAction_s* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  if (msg->id == kMsgActionPre) {
    if (action->action != nullptr) {
      const uint32_t id = action->action->action;
      if (id >= kActionBack && id <= kActionClose) {
        DisableRows(self);
      }
    }
    action->answer = 1;
  } else if (msg->id == kMsgAction) {
    const uint32_t id = action->action != nullptr ? action->action->action : kActionNone;
    switch (id) {
      case kActionTop10:
        Ingame_Journal_LeaderboardDisplay___MeSetViewTop10(self);
        action->answer = 1;
        break;
      case kActionMe:
        Ingame_Journal_LeaderboardDisplay___MeSetViewMe(self);
        action->answer = 1;
        break;
      case kActionFriends:
        Ingame_Journal_LeaderboardDisplay___MeSetViewFriends(self);
        action->answer = 1;
        break;
      case kActionGamerCard: {
        uint64_t xuid = 0;
        if (Ingame_Journal_LeaderboardDisplay_List___MeGetSelectedRowData(self->list, &xuid) != 0) {
          platform::online::onlineShowGamerCard(uiSystemInstGetUserIndex(), xuid);
        }
        action->answer = 1;
        break;
      }
      case kActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
        action->answer = 1;
        break;
      case kActionClose:
        CloseJournal(self);
        action->answer = 1;
        break;
      case kActionSwitch:
        Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboard(self);
        break;
      case kActionSwitchFromAnimal:
        Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboardFromAnimal(self);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_8260DF00, Ingame_Journal_LeaderboardDisplay__GameMessageHandler);

}  // namespace detip::native::ui

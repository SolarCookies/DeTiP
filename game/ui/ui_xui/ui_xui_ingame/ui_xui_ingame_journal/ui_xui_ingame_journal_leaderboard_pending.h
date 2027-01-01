#pragma once

// ui_xui_ingame journal leaderboards, native: what the journal's leaderboard display and leaderboard menu (stage 1
// ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboarddisplay.cpp and _leaderboardmenu.cpp) call that has no native
// version yet, beyond what ui_xui_ingame_journal_alerts_pending.h, ui_xui_ingame_journal_core_pending.h and
// ui_xui_ingame_experiencebar_pending.h already declare. Declared only, with the guest symbol each stands for.
//
// A few declarations are not guest functions but fields the original reads inline from structures with no native
// layout yet. They are accessors, with the address or offset the original reads.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::live {
struct liveFriendsListInst_s;  // a friends list (game/live/live_types.h, 19852 bytes on the guest)
using liveFriendsList_s = liveFriendsListInst_s;
}  // namespace detip::native::live

namespace detip::native::ui {

// FrontendOptionsListItems::GetItemCount(this) (sub_825C7400, stage 1 ui_xui_frontend): the count a list keeps at +100,
// which the leaderboard menu's list shares.
int32_t FrontendOptionsListItems__GetItemCount(void* self);

// The page of a journal page's init data (JournalPageInit_s +0) and the page's +44 word, which for a leaderboard page
// is its board (JournalPage_s names it secondSelection). Native only, for the leaderboard display: the journal's types
// (ui_xui_ingame_journal_types.h, through ui_xui_ingame_journal_core_pending.h) can not be included beside the
// leaderboard reads (support_pinata_label_pending.h), as both pending headers declare ui::uiGameGetIngameAllsObj with
// other return types. Defined in ui_xui_ingame_journal.cpp.
struct JournalPage_s;
struct JournalPageInit_s;
JournalPage_s* JournalPageInitGetPage(const JournalPageInit_s* init);
uint32_t JournalPageGetLeaderboard(const JournalPage_s* page);

// The calls the display shares with the journal's core pages, declared as ui_xui_ingame_journal_core_pending.h does
// (which it can not include, see above): XuiContainerSetTopItem(container, index) (sub_825C7770), uiSetText(handle,
// text) (sub_82294B28), uiSystemPinataCloseJournal(scene, a, b) (sub_825B63A8) and uiGameSetDefaultInMenuCanDos()
// (sub_825AF158).
int32_t XuiContainerSetTopItem(uiXuiHandle container, int32_t index);
int32_t uiSetText(uiXuiHandle handle, const char16_t* text);
void uiSystemPinataCloseJournal(app::appScene_s* scene, uint32_t a, uint32_t b);
void uiGameSetDefaultInMenuCanDos();

// The characters of an html text (XuiHTMLText +0), as the leaderboard menu's sort reads them. Read inline.
const char16_t* uiXuiHtmlTextGetText(const uiXuiHtmlText_s* html);

// The DestroyInstance every journal list registers with (JournalVillageGossipList::DestroyInstance, sub_82612C08, stage
// 1 ui_xui_frontend_searchlist.cpp). (As in ui_xui_ingame_journal_core_pending.h.)
int32_t JournalVillageGossipList__DestroyInstance(void* instance);

// One list class of a uiXui...RegisterClasses (native only): as RegisterSceneClass, an XuiList with the lists' shared
// DestroyInstance.
inline void RegisterListClass(const char16_t* name, uiXuiCreateInstanceFunc create) {
  uiXuiClassInfo_s info = {};
  info.name = name;
  info.baseName = u"XuiList";  // 0x82127F9C
  info.objectProc = CXuiElementImplBase___ObjectProc;
  info.createInstance = create;
  info.destroyInstance = JournalVillageGossipList__DestroyInstance;
  uiXuiClass_s* handle = nullptr;
  uiXuiRegisterClass(&info, &handle);
  uiXuiFindClass(name);
  uiXuiFindClass(info.baseName);
}

// The instance of a handle of a registered class (the X__GetObjectFromHandle getters: the class and its base looked up
// by name, which natively the UI does itself, so the answers are dropped; then XuiObjectFromHandle). Null when the
// handle has none.
template <typename T>
T* ObjectOfClass(uiXuiHandle handle, const char16_t* name, const char16_t* baseName) {
  uiXuiFindClass(name);
  uiXuiFindClass(baseName);
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<T*>(object);
}

}  // namespace detip::native::ui

namespace detip::native::live {

// The local user group (the word at 0x82C4AC70 +4, -1 for none). Read inline. (As in cursor_pending.h.)
int32_t liveGetLocalUserGroup();
// A user of the live user group (g_meLiveUserGroup, 72 bytes a user): its sign in state (+72 of the group for user 0,
// 2 signed in online) and its xuid (+64). Read inline.
int32_t liveUserGroupGetSigninState(int32_t user);
uint64_t liveUserGroupGetUserXuid(int32_t user);

// The friends list: liveFriendsListSetup(list, user, properties) (sub_8222CF58), liveFriendsListTick(list)
// (sub_8222D148) and liveFriendsListRelease(list) (sub_8222CEE8); made with RtlAllocateHeap (19852 bytes on the guest),
// natively liveFriendsListAllocate. Its state (+8, 2 ready), its count (+4) and a friend's gamer id (+56) of its 196
// byte entries. Read inline. (As in ui_xui_ingame_competition_lobby_pending.h.)
liveFriendsList_s* liveFriendsListAllocate();
void liveFriendsListSetup(liveFriendsList_s* list, uint32_t user, uint32_t properties);
int32_t liveFriendsListTick(liveFriendsList_s* list);
void liveFriendsListRelease(liveFriendsList_s* list);
int32_t liveFriendsListGetState(const liveFriendsList_s* list);
uint32_t liveFriendsListGetCount(const liveFriendsList_s* list);
uint64_t liveFriendsListGetXuid(const liveFriendsList_s* list, uint32_t index);

}  // namespace detip::native::live


namespace detip::native::platform::online {

// The gamer card of a player shown to a user (XShowGamerCardUI, sub_82AFD150). Local only for now: nothing shows.
uint32_t onlineShowGamerCard(uint32_t user, uint64_t xuid);

}  // namespace detip::native::platform::online

namespace detip::native::app {

// Me_24's seconds (0x82C34530, the tick counter's word at +8): the game clock. Read inline. (As in db_pending.h.)
float appGetGameSeconds();

}  // namespace detip::native::app

#pragma once

// ui_xui_ingame_journal_leaderboardmenu, native: the journal's leaderboard menu (Ingame_Journal_LeaderboardMenu, scene
// 58), a list of every leaderboard the game keeps (Ingame_Journal_LeaderboardMenu_List; the unranked ones first, the
// rest by name), which opens the chosen one. Offsets in the comments are the guest's, and in the 32 bit check mode the
// sizes are the guest's (asserted below).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboard_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// Ingame_Journal_LeaderboardMenu (500 bytes): its init data is a JournalPageInit_s, whose page keeps the list's
// selection.
struct Ingame_Journal_LeaderboardMenu_s {
  uiXuiScenePinata_s base;              // +0x000
  Ptr<JournalPage_s> page;              // +0x1D8
  uiXuiHandle list;                     // +0x1DC list_Leaderboards
  uiXuiHandle titleButton;              // +0x1E0 button_Title
  int32_t closing;                      // +0x1E4 set once the list is disabled for good
  int32_t cursorHidden;                 // +0x1E8 the cursor still to be shown
  Ptr<JournalCursor_s> cursor;          // +0x1EC
  uiXuiHandle cursorButton;             // +0x1F0 button_Cursor
};

// Ingame_Journal_LeaderboardMenu_List (a hyper list, 104 bytes): each unit's data is its leaderboard.
struct Ingame_Journal_LeaderboardMenu_List_s {
  uiXuiHyperList_s hyper;               // +0x00
  uint32_t shown;                       // +0x64 how many leaderboards are listed
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(Ingame_Journal_LeaderboardMenu_s) == 500 && offsetof(Ingame_Journal_LeaderboardMenu_s, cursor) == 492);
static_assert(sizeof(Ingame_Journal_LeaderboardMenu_List_s) == 104);
#endif

// Ingame_Journal_LeaderboardMenu_List.
const uiXuiHyperListFuncs_s* Ingame_Journal_LeaderboardMenu_ListGetFuncs();  // native only
int32_t Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
int32_t JournalEntryOptionList__DispatchMessageMap(void* self, uiXuiMessage_s* msg);  // the same, folded
Ingame_Journal_LeaderboardMenu_List_s* Ingame_Journal_LeaderboardMenu_List__GetObjectFromHandle(uiXuiHandle handle);
int32_t Ingame_Journal_LeaderboardMenu_List__CreateInstance(uiXuiHandle object, void** out);
void* Ingame_Journal_LeaderboardMenu_List__ScalarDeletingDestructor(void* self, uint32_t flags);
uint32_t Ingame_Journal_LeaderboardMenu_List___MeInitHyperListUnit(Ingame_Journal_LeaderboardMenu_List_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);

// Ingame_Journal_LeaderboardMenu.
const JournalPageFuncs_s* Ingame_Journal_LeaderboardMenuGetFuncs();  // native only
int32_t Ingame_Journal_LeaderboardMenu__CreateInstance(uiXuiHandle object, void** out);
uint32_t Ingame_Journal_LeaderboardMenu__OnInit(Ingame_Journal_LeaderboardMenu_s* self, const JournalPageInit_s* init);
void Ingame_Journal_LeaderboardMenu__OnDestroy(Ingame_Journal_LeaderboardMenu_s* self);
void Ingame_Journal_LeaderboardMenu__OnTick(Ingame_Journal_LeaderboardMenu_s* self, float seconds);
void Ingame_Journal_LeaderboardMenu__GameMessageHandler(Ingame_Journal_LeaderboardMenu_s* self, obj::objMsg_s* msg);
uint32_t Ingame_Journal_LeaderboardMenu__OnNotifySelChanged(Ingame_Journal_LeaderboardMenu_s* self, uiXuiHandle source);
void Ingame_Journal_LeaderboardMenu_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
int32_t Ingame_Journal_LeaderboardMenu__CompareItems(const void* a, const void* b);
void uiXuiIngameJournalLeaderboardMenuRegisterClasses();

}  // namespace detip::native::ui

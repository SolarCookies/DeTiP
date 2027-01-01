#pragma once

// ui_xui_ingame_journal_leaderboarddisplay, native: the journal's leaderboard display (Ingame_Journal_LeaderboardDisplay3
// and 4, scenes 59 and 60, one class): a list of a leaderboard's rows (Ingame_Journal_LeaderboardDisplay_List) viewed as
// the top ten, around the player or among friends. Offsets in the comments are the guest's, and in the 32 bit check
// mode the sizes are the guest's (asserted below).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboard_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

struct JournalPage_s;      // ui_xui_ingame_journal_types.h
struct JournalPageInit_s;  // ui_xui_ingame_journal_types.h

// The views of the list.
inline constexpr int32_t kLeaderboardViewMe = 0;
inline constexpr int32_t kLeaderboardViewTop10 = 1;
inline constexpr int32_t kLeaderboardViewFriends = 2;

// Ingame_Journal_LeaderboardDisplay_List (an XuiClassBasicList_c, 40 bytes).
struct Ingame_Journal_LeaderboardDisplay_List_s {
  uiXuiBasicList_s list;                    // +0x00
  int32_t count;                            // +0x0C the rows shown
  int32_t friendsRead;                      // +0x10 the number of the friends read shown, -1 for none
  Ptr<live::liveFriendsList_s> friends;     // +0x14
  float changed;                            // +0x18 when the rows around the selection are wanted, -1 once asked for
  int32_t moved;                            // +0x1C the selection was just placed, the rows not read yet
  uint32_t board;                           // +0x20 the leaderboard shown
  int32_t view;                             // +0x24 kLeaderboardView*
};

// Ingame_Journal_LeaderboardDisplay (488 bytes): its init data is a JournalPageInit_s, whose page holds the board in its
// +44 word (JournalPage_s names it secondSelection).
struct Ingame_Journal_LeaderboardDisplay_s {
  uiXuiScenePinata_s base;                            // +0x000
  Ptr<JournalPage_s> page;                            // +0x1D8
  uiXuiHandle listHandle;                             // +0x1DC list_LeaderboardDisplay
  Ptr<Ingame_Journal_LeaderboardDisplay_List_s> list; // +0x1E0
  int32_t closing;                                    // +0x1E4 set once the list is disabled for good
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(Ingame_Journal_LeaderboardDisplay_List_s) == 40 && offsetof(Ingame_Journal_LeaderboardDisplay_List_s, view) == 36);
static_assert(sizeof(Ingame_Journal_LeaderboardDisplay_s) == 488 && offsetof(Ingame_Journal_LeaderboardDisplay_s, closing) == 484);
#endif

// Ingame_Journal_LeaderboardDisplay_List.
const uiXuiBasicListFuncs_s* Ingame_Journal_LeaderboardDisplay_ListGetFuncs();  // native only
Ingame_Journal_LeaderboardDisplay_List_s* Ingame_Journal_LeaderboardDisplay_List__GetObjectFromHandle(uiXuiHandle handle);
int32_t Ingame_Journal_LeaderboardDisplay_List__CreateInstance(uiXuiHandle object, void** out);
void* Ingame_Journal_LeaderboardDisplay_List__scalar_deleting_dtor(void* self, uint32_t flags);
void Ingame_Journal_LeaderboardDisplay_List__dtor(Ingame_Journal_LeaderboardDisplay_List_s* self);
uint32_t Ingame_Journal_LeaderboardDisplay_List___MeGetSelectedRowData(Ingame_Journal_LeaderboardDisplay_List_s* self, uint64_t* out);
void Ingame_Journal_LeaderboardDisplay_List__OnInit(Ingame_Journal_LeaderboardDisplay_List_s* self);
void Ingame_Journal_LeaderboardDisplay_List__OnTick(Ingame_Journal_LeaderboardDisplay_List_s* self);
void Ingame_Journal_LeaderboardDisplay_List__OnSetCurrentSelection(Ingame_Journal_LeaderboardDisplay_List_s* self);
uint32_t Ingame_Journal_LeaderboardDisplay_List__GetText(Ingame_Journal_LeaderboardDisplay_List_s* self, Ptr<const void>* out, uint32_t row, uint32_t column);
int32_t Ingame_Journal_LeaderboardDisplay_List__GetItemCount(Ingame_Journal_LeaderboardDisplay_List_s* self);

// Ingame_Journal_LeaderboardDisplay.
const uiXuiSceneFuncs_s* Ingame_Journal_LeaderboardDisplayGetFuncs();  // native only
int32_t Ingame_Journal_LeaderboardDisplay3__CreateInstance(uiXuiHandle object, void** out);
int32_t Ingame_Journal_LeaderboardDisplay4__CreateInstance(uiXuiHandle object, void** out);
uint32_t Ingame_Journal_LeaderboardDisplay__OnInit(Ingame_Journal_LeaderboardDisplay_s* self, const JournalPageInit_s* init);
void Ingame_Journal_LeaderboardDisplay__OnTick(Ingame_Journal_LeaderboardDisplay_s* self, float seconds);
void Ingame_Journal_LeaderboardDisplay__OnDestroy(Ingame_Journal_LeaderboardDisplay_s* self);
void Ingame_Journal_LeaderboardDisplay___MeSetViewTop10(Ingame_Journal_LeaderboardDisplay_s* self);
void Ingame_Journal_LeaderboardDisplay___MeSetViewMe(Ingame_Journal_LeaderboardDisplay_s* self);
void Ingame_Journal_LeaderboardDisplay___MeSetViewFriends(Ingame_Journal_LeaderboardDisplay_s* self);
void Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboard(Ingame_Journal_LeaderboardDisplay_s* self);
void Ingame_Journal_LeaderboardDisplay___MeSwitchLeaderboardFromAnimal(Ingame_Journal_LeaderboardDisplay_s* self);
void Ingame_Journal_LeaderboardDisplay__GameMessageHandler(Ingame_Journal_LeaderboardDisplay_s* self, obj::objMsg_s* msg);
void uiXuiIngameJournalLeaderboardDisplayRegisterClasses();

}  // namespace detip::native::ui

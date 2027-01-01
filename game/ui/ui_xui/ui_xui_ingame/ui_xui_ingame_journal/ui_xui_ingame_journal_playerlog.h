#pragma once

// ui_xui_ingame_journal_playerlog, native: the journal's player log pages (JournalPlayerLog, scene 54) and their list
// (stage 1 ui_xui_ingame_journal_playerlog.cpp): the player's saved alerts, newest first, over two lists of seven, with
// back and forward buttons between the pages and a cursor over the selected alert, which opens what it is about. The
// player photos page's CreateInstance and getter link here too.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_playerstatus.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"

namespace detip::native::ui {

// JournalPlayerLog (scene 54, 516 bytes).
inline constexpr uint32_t kJournalPlayerLogLists = 2;
struct JournalPlayerLog_s {
  uiXuiScenePinata_s base;                      // +0x000
  uiXuiHandle lists[kJournalPlayerLogLists];    // +0x1D8 list_Alerts1, list_Alerts2
  uiXuiHandle cursorButton;                     // +0x1E0 button_Cursor
  uiXuiHandle backButton;                       // +0x1E4 backButton
  uiXuiHandle forwardButton;                    // +0x1E8 forwardButton
  Ptr<JournalPage_s> page;                      // +0x1EC
  int32_t focused;                              // +0x1F0 the page's focus as last seen
  Ptr<JournalCursor_s> cursor;                  // +0x1F4
  uint32_t currentList;                         // +0x1F8 the list with the focus
  int32_t busy;                                 // +0x1FC an action runs, the lists disabled
  Ptr<player::playerAlerts_s> alerts;           // +0x200 the journal player's alerts
};

// JournalPlayerLogList (112 bytes): the hyper list over the player's alerts, the first one it shows (-1 before any) and
// how many (seven at most).
struct JournalPlayerLogList_s {
  uiXuiHyperList_s hyper;                 // +0x00
  Ptr<player::playerAlerts_s> alerts;     // +0x64
  uint32_t first;                         // +0x68
  int32_t count;                          // +0x6C
};

// JournalUnlockedImages::OnOpenShow is the player log's open slot: the log keeps its lists and its focused list where
// the unlocked images page does.
static_assert(offsetof(JournalPlayerLog_s, lists) == offsetof(JournalUnlockedImages_s, lists) && offsetof(JournalPlayerLog_s, currentList) == offsetof(JournalUnlockedImages_s, currentList));
static_assert(offsetof(JournalPlayerPhotos_s, lists) == offsetof(JournalUnlockedImages_s, lists) && offsetof(JournalPlayerPhotos_s, currentList) == offsetof(JournalUnlockedImages_s, currentList));

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalPlayerLog_s) == 516 && offsetof(JournalPlayerLog_s, alerts) == 512 && sizeof(JournalPlayerLogList_s) == 112);
#endif

// ui_xui_ingame_journal_playerlog.cpp.
const uiXuiSceneFuncs_s* JournalPlayerLogGetFuncs();  // native only
const uiXuiHyperListFuncs_s* JournalPlayerLogListGetFuncs();  // native only
const JournalPageFuncs_s* JournalPlayerPhotosGetFuncs();  // native only
int32_t JournalPlayerLog__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalPlayerLog__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
JournalPlayerLogList_s* JournalPlayerLogList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalPlayerLogList__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalPlayerLog__OnInit(JournalPlayerLog_s* self, const JournalPageInit_s* init);
void JournalPlayerLog__OnDestroy(JournalPlayerLog_s* self);
void JournalPlayerLog__OnTick(JournalPlayerLog_s* self, float seconds);
uint32_t JournalPlayerLog__OnPressing(JournalPlayerLog_s* self, uiXuiHandle control, uint32_t key);
void JournalPlayerLog__SetCursorStuff(JournalPlayerLog_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalPlayerLog_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalPlayerLog___MeUpdateBackForwardButtons(JournalPlayerLog_s* self, uint32_t show);
uint32_t JournalPlayerLog__OnNotifySelChanged(JournalPlayerLog_s* self, uiXuiHandle source);
uint32_t JournalPlayerLog__OnSetFocus(JournalPlayerLog_s* self);
uiXuiHandle JournalPlayerLog__OnControlNavigate(JournalPlayerLog_s* self, uiXuiHandle target);
void JournalPlayerLog___MeItemSelected(JournalPlayerLog_s* self);
void JournalPlayerLog__GameMessageHandler(JournalPlayerLog_s* self, obj::objMsg_s* msg);
JournalPlayerLogList_s* JournalPlayerLogList__vector_deleting_dtor(JournalPlayerLogList_s* self, uint32_t flags);
void JournalPlayerLogList__SetAlerts(JournalPlayerLogList_s* self, player::playerAlerts_s* alerts, uint32_t first, int32_t selection, int32_t link, uint32_t current);
int32_t JournalPlayerLogList___MeGetAwardAlertTargetTag(const uiJournalSavedAlert_s* alert);
void uiXuiIngameJournalPlayerLogRegisterClasses();
JournalPlayerPhotos_s* JournalPlayerPhotos__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalPlayerPhotos__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalPlayerLogList___MeInitHyperListUnit(JournalPlayerLogList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t row);
void JournalPlayerLogList___MeInitAlertItem(JournalPlayerLogList_s* self, const uiJournalSavedAlert_s* alert, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t kind);

}  // namespace detip::native::ui

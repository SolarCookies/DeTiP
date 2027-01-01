#pragma once

// ui_xui_ingame_journal_residents, native: the journal's residents pages (JournalResidents, scene 63) and their list
// (stage 1 ui_xui_ingame_journal_residents.cpp): the garden's residents sorted by name over two lists of seven, with
// back and forward buttons between the pages and a cursor over the selected one. The message map and the navigate slot
// are shared with the other list pages.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_contents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"

namespace detip::native::ui {

// JournalResidents (scene 63, 516 bytes).
inline constexpr uint32_t kJournalResidentsLists = 2;
struct JournalResidents_s {
  uiXuiScenePinata_s base;                     // +0x000
  uiXuiHandle lists[kJournalResidentsLists];   // +0x1D8 list_Entries1, list_Entries2
  uiXuiHandle cursorButton;                    // +0x1E0 button_Cursor
  uiXuiHandle backButton;                      // +0x1E4 backButton
  uiXuiHandle forwardButton;                   // +0x1E8 forwardButton
  Ptr<JournalPage_s> page;                     // +0x1EC
  int32_t focused;                             // +0x1F0 the page's focus as last seen
  Ptr<JournalCursor_s> cursor;                 // +0x1F4
  uint32_t currentList;                        // +0x1F8 the list with the focus
  int32_t wantedSelection;                     // +0x1FC the selection for the list taking the focus, below 0 for none
  int32_t picking;                             // +0x200 a resident's pip runs, the lists disabled
};

// The residents list (112 bytes) is the journal page list; it shows the residents (avatars) from the page's first.
using JournalResidentsList_s = JournalContentsList_s;

// JournalResidents::OnControlNavigate serves the award and photos pages too: their leaving flag sits where the
// residents page's picking flag does.
static_assert(offsetof(JournalResidents_s, picking) == offsetof(JournalAwards_s, leaving));

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalResidents_s) == 516 && offsetof(JournalResidents_s, page) == 492 && offsetof(JournalResidents_s, picking) == 512);
#endif

// ui_xui_ingame_journal_residents.cpp.
const JournalPageFuncs_s* JournalResidentsGetFuncs();  // native only
const uiXuiHyperListFuncs_s* JournalResidentsListGetFuncs();  // native only
uiXuiHandle JournalResidents__OnControlNavigate(uiXuiScene_s* self, uiXuiHandle target, uiXuiHandle control);
int32_t JournalResidents__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalResidents__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
JournalResidentsList_s* JournalResidentsList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalResidentsList__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalResidents__OnInit(JournalResidents_s* self, const JournalPageInit_s* init);
void JournalResidents__OnOpenShow(JournalResidents_s* self);
void JournalResidents__OnDestroy(JournalResidents_s* self);
void JournalResidents___MeInitPageLists(JournalResidents_s* self);
void JournalResidents__OnTick(JournalResidents_s* self, float seconds);
uint32_t JournalResidents__OnPressing(JournalResidents_s* self, uiXuiHandle control, uint32_t key);
void JournalResidents__SetCursorStuff(JournalResidents_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalResidents_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalResidents___MePipFinished(JournalResidents_s* self, uint32_t a, uint32_t cancelled);
void JournalResidents___MeUpdateBackForwardButtons(JournalResidents_s* self, uint32_t show);
void JournalResidents___MeItemSelected(JournalResidents_s* self);
void JournalResidents__GameMessageHandler(JournalResidents_s* self, obj::objMsg_s* msg);
int32_t JournalResidents___MeCompareResidentsListEntries(const void* a, const void* b);
void JournalResidents___MeHandleAvatarRemoved(JournalResidents_s* self, avatar::avatarInst_s* avatar);
uint32_t JournalResidentsList___MeInitHyperListUnit(JournalResidentsList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
void uiXuiIngameJournalResidentsRegisterClasses();
void JournalResidents___MeInitAndSortResidentsList();

}  // namespace detip::native::ui

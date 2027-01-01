#pragma once

// ui_xui_ingame_journal_mvp, native: the journal's most valuable pinata page of a species (JournalMVP, scene 62) and
// its list (stage 1 ui_xui_ingame_journal_mvp.cpp): the player's best ten of that species, with a cursor over the
// selected one.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_contents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"

namespace detip::native::ui {

// JournalMVP (scene 62, 496 bytes).
struct JournalMVP_s {
  uiXuiScenePinata_s base;        // +0x000
  uiXuiHandle list;               // +0x1D8 list_Entries
  uiXuiHandle cursorButton;       // +0x1DC button_Cursor
  uiXuiHandle animalText;         // +0x1E0 text_Animal
  Ptr<JournalPage_s> page;        // +0x1E4 its tag the species
  int32_t focused;                // +0x1E8 the page's focus as last seen
  Ptr<JournalCursor_s> cursor;    // +0x1EC
};

// JournalMVPList (128 bytes): the journal page list over the most valuable list's entries (player::playerMVPEntry_s),
// and the aids of the icons of an entry whose animal is gone (icon_gravestone) and of a young one (icon_pacifier).
struct JournalMVPList_s {
  JournalContentsList_s list;     // +0x00
  uint8_t graveIcon[8];           // +0x70
  uint8_t youngIcon[8];           // +0x78
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalMVP_s) == 496 && offsetof(JournalMVP_s, page) == 484 && offsetof(JournalMVP_s, cursor) == 492);
static_assert(sizeof(JournalMVPList_s) == 128);
#endif

// ui_xui_ingame_journal_mvp.cpp.
const JournalPageFuncs_s* JournalMVPGetFuncs();  // native only
const uiXuiHyperListFuncs_s* JournalMVPListGetFuncs();  // native only
int32_t JournalMVP__CreateInstance(uiXuiHandle object, void** out);
JournalMVPList_s* JournalMVPList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalMVPList__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalMVP__OnInit(JournalMVP_s* self, const JournalPageInit_s* init);
void JournalMVP__OnOpenShow(JournalMVP_s* self);
void JournalMVP__OnDestroy(JournalMVP_s* self);
void JournalMVP__OnTick(JournalMVP_s* self, float seconds);
void JournalMVP__SetCursorStuff(JournalMVP_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalMVP_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
uint32_t JournalMVP__OnNotifySelChanged(JournalMVP_s* self, uiXuiHandle source, uint32_t a, uint32_t* handled);
void JournalMVP__GameMessageHandler(JournalMVP_s* self, obj::objMsg_s* msg);
uint32_t JournalMVPList___MeInitHyperListUnit(JournalMVPList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
void uiXuiIngameJournalMVPRegisterClasses();

}  // namespace detip::native::ui

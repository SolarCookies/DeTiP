#pragma once

// ui_xui_ingame_journal_contents, native: the journal's contents pages (JournalContents, scene 48) and their list
// (JournalContentsList), the section entries they show and the list layout the journal's other page lists share (stage
// 1 ui_xui_ingame_journal_contents.cpp).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::ui {

// A list of a journal page (112 bytes): the hyper list, the dsList2_s of what it shows, the first of those it shows
// and how many (seven at most). The contents, computer records, residents and most valuable lists share it (and its
// deleting destructor, JournalContents::ListScalarDeletingDestructor).
struct JournalContentsList_s {
  uiXuiHyperList_s hyper;        // +0x00
  Ptr<ds::dsList2_s> entries;    // +0x64
  uint32_t first;                // +0x68
  int32_t count;                 // +0x6C
};

// An entry of a contents section (528 bytes): a tag's page or a how to page, its icon and its name.
inline constexpr int32_t kContentsEntryTag = 1;
inline constexpr int32_t kContentsEntryHowTo = 2;
inline constexpr uint32_t kContentsNameChars = 256;
struct JournalContentsEntry_s {
  int32_t kind;                          // +0x000 kContentsEntry*
  int32_t tag;                           // +0x004 its tag, or its how to page
  uint8_t icon[8];                       // +0x008 the icon's aid, 0 for none
  char16_t name[kContentsNameChars];     // +0x010
};

// JournalContents (scene 48, 524 bytes): two lists of seven entries side by side with back and forward buttons (and
// their dpad twins) and the journal cursor.
inline constexpr uint32_t kJournalContentsLists = 2;
struct JournalContents_s {
  uiXuiScenePinata_s base;                     // +0x000
  uiXuiHandle lists[kJournalContentsLists];    // +0x1D8 list_Entries1, list_Entries2
  uiXuiHandle cursorButton;                    // +0x1E0 button_Cursor
  uiXuiHandle backButton;                      // +0x1E4 backButton
  uiXuiHandle forwardButton;                   // +0x1E8 forwardButton
  uiXuiHandle backButtonDpad;                  // +0x1EC backButtonDpad
  uiXuiHandle forwardButtonDpad;               // +0x1F0 forwardButtonDpad
  Ptr<JournalPage_s> page;                     // +0x1F4
  int32_t shownPage;                           // +0x1F8 the page's focus as last seen, 0 on the first page
  Ptr<JournalCursor_s> cursor;                 // +0x1FC
  uint32_t side;                               // +0x200 the list with the focus
  int32_t selection;                           // +0x204 the selection to restore, below 0 for none
  int32_t leaving;                             // +0x208 a back or close action disabled the lists
};

// JournalAwards::SetCursorStuff serves this page too: the page's shown page and cursor sit where the award page's
// focus and cursor do.
static_assert(offsetof(JournalContents_s, cursor) == offsetof(JournalAwards_s, cursor) && offsetof(JournalContents_s, shownPage) == offsetof(JournalAwards_s, focused));

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalContentsList_s) == 112 && sizeof(JournalContentsEntry_s) == 528);
static_assert(sizeof(JournalContents_s) == 524 && offsetof(JournalContents_s, page) == 500 && offsetof(JournalContents_s, cursor) == 508);
#endif

// ui_xui_ingame_journal_contents.cpp.
const JournalPageFuncs_s* JournalContentsGetFuncs();  // native only
const uiXuiHyperListFuncs_s* JournalContentsListGetFuncs();  // native only
int32_t JournalContents__CreateInstance(uiXuiHandle object, void** out);
JournalContentsList_s* JournalContentsList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalContentsList__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalContents__OnInit(JournalContents_s* self, const JournalPageInit_s* init);
void JournalContents__OnDestroy(JournalContents_s* self);
void JournalContents__OnTick(JournalContents_s* self, float seconds);
uint32_t JournalContents__OnPressing(JournalContents_s* self, uiXuiHandle control, uint32_t key);
void JournalContents_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalContents___MeUpdateBackForwardButtons(JournalContents_s* self, uint32_t enabled);
uint32_t JournalContents__OnNotifySelChanged(JournalContents_s* self, uiXuiHandle source, uint32_t a, uint32_t* handled);
void JournalContents__GameMessageHandler(JournalContents_s* self, obj::objMsg_s* msg);
void meGetTagClassAndHowToFromSection(uint32_t section, int32_t* tagClasses, int32_t* howTos);
int32_t JournalContents_meCompareSectionListEntries(const void* a, const void* b);
void JournalContents___MeInitAndSortSectionList(JournalContents_s* self);
void JournalContents___MeAddTagsOfClass(JournalContents_s* self, int32_t tagClass);
void JournalContents___MeAddHowToEntries(JournalContents_s* self);
void* JournalContents__ListScalarDeletingDestructor(void* self, uint32_t flags);
uint32_t JournalContentsList___MeInitHyperListUnit(JournalContentsList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
void uiXuiIngameJournalContentsRegisterClasses();
int32_t contentsEntry_Serialise(serialise::serialiseStream_s* stream, JournalContentsEntry_s* entry);

}  // namespace detip::native::ui

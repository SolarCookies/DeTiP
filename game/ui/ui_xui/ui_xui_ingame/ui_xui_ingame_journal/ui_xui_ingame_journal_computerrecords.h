#pragma once

// ui_xui_ingame_journal_computerrecords, native: the journal's computer records pages (JournalComputerRecords, scene
// 67) and their list (stage 1 ui_xui_ingame_journal_computerrecords.cpp): two lists of seven seen pinatas side by side
// with back and forward buttons and the journal cursor.

#include <cstddef>
#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_contents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"

namespace detip::native::ui {

// JournalComputerRecords (scene 67, 524 bytes) has the contents page's layout: the same children (two lists, the
// cursor control, back and forward buttons and their dpad twins), the journal page, the shown page, the cursor, the
// focused side, the selection to restore and the leaving flag. The vtables share the open, navigate and selection
// change slots. Its list (112 bytes) is the journal page list.
using JournalComputerRecords_s = JournalContents_s;
using JournalComputerRecordsList_s = JournalContentsList_s;

// An entry of the records (528 bytes): a seen pinata's tag, its icon and its name.
inline constexpr uint32_t kRecordsNameChars = 256;
struct JournalComputerRecordsEntry_s {
  int32_t tag;                          // +0x000
  uint32_t unknown_004;
  uint8_t icon[8];                      // +0x008 the icon's aid, 0 for none
  char16_t name[kRecordsNameChars];     // +0x010
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalComputerRecordsEntry_s) == 528);
#endif

// ui_xui_ingame_journal_computerrecords.cpp.
const JournalPageFuncs_s* JournalComputerRecordsGetFuncs();  // native only
const uiXuiHyperListFuncs_s* JournalComputerRecordsListGetFuncs();  // native only
int32_t JournalComputerRecords__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalComputerRecords__OnInit(JournalComputerRecords_s* self, const JournalPageInit_s* init);
JournalComputerRecordsList_s* JournalComputerRecordsList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalComputerRecordsList__CreateInstance(uiXuiHandle object, void** out);
void JournalComputerRecords__OnOpenShow(JournalComputerRecords_s* self);
void JournalComputerRecords__OnDestroy(JournalComputerRecords_s* self);
void JournalComputerRecords__OnTick(JournalComputerRecords_s* self, float seconds);
uint32_t JournalComputerRecords__OnPressing(JournalComputerRecords_s* self, uiXuiHandle control, uint32_t key);
void JournalComputerRecords_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalComputerRecords___MeUpdateBackForwardButtons(JournalComputerRecords_s* self, uint32_t enabled);
uiXuiHandle JournalComputerRecords__MeEntryIfAny(JournalComputerRecords_s* self, uiXuiHandle entry);
void JournalComputerRecords__GameMessageHandler(JournalComputerRecords_s* self, obj::objMsg_s* msg);
void JournalComputerRecords___MeAddTagsOfClass(JournalComputerRecords_s* self, uint32_t tagClass);
int32_t JournalComputerRecords_meCompareSectionListEntries(const void* a, const void* b);
uint32_t JournalComputerRecordsList___MeInitHyperListUnit(JournalComputerRecordsList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
void uiXuiIngameJournalComputerRecordsRegisterClasses();

}  // namespace detip::native::ui

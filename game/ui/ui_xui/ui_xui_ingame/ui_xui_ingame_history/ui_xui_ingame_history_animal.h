#pragma once

// ui_xui_ingame_history_animal, native: an animal's history scene (HistoryAnimal, scene 46) with its list of event kinds
// (HistoryAnimal_List_Events) and the details text of the kind picked (HistoryAnimal_Edit_Details); and the parts of the
// harvest menu that share the source file: the garden effects it offers, its portraits and the cursor over them
// (HistoryCursor). The harvest menu scene itself is in ui_xui_ingame_experiencebar.h. Offsets in the comments are the
// guest's, and in the 32 bit check mode the sizes are the guest's (asserted below).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::requirements {
struct requirementsMemory_s;
struct requirementsMemoryUnit_s;
}  // namespace detip::native::requirements

namespace detip::native::ui {

struct HarvestMenu_s;

// ---------------------------------------------------------------------------------------------------------------------
// HistoryAnimal
// ---------------------------------------------------------------------------------------------------------------------

// HistoryAnimal (scene 46, 484 bytes): its init data is the animal.
struct HistoryAnimal_s {
  uiXuiScenePinata_s base;               // +0x000
  uiXuiHandle listEvents;                // +0x1D8 the "list_Events" list
  uiXuiHandle editDetails;               // +0x1DC the "edit_Details" text
  Ptr<avatar::avatarInst_s> avatar;      // +0x1E0 null once it is gone
};

// HistoryAnimal_List_Events (an XuiList, 28 bytes): the 24 event kinds.
struct HistoryAnimal_List_Events_s {
  uiXuiList_s list;
};

// HistoryAnimal_Edit_Details (an XuiEdit, 8 bytes): its vtable is an element's (uiXuiElementFuncs_s).
struct HistoryAnimal_Edit_Details_s {
  uiXuiElementImpl_s impl;
};

// The tag counts _MeCountTags gathers: the event kind and a list of { tag, count } blocks (HistoryTagCount_s).
struct HistoryTagCount_s {
  int32_t tag;
  uint32_t count;
};
struct HistoryTagCounts_s {
  int32_t kind;
  ds::dsList2_s list;
};

// ---------------------------------------------------------------------------------------------------------------------
// The harvest menu's parts
// ---------------------------------------------------------------------------------------------------------------------

// A garden effect the menu offers (12 bytes): its tag class (46, "Unknown", for an empty slot), its class icon's open
// texture and whether it is on.
inline constexpr int32_t kHarvestMenuEffectNone = 46;
inline constexpr uint32_t kHarvestMenuEffects = 5;
struct HarvestMenuEffect_s {
  int32_t type;
  Ptr<const void> texture;
  uint32_t active;
};

// The effects (68 bytes at the menu's +472).
struct HarvestMenuEffects_s {
  Ptr<HarvestMenu_s> menu;                             // +0x00
  int32_t count;                                       // +0x04 the effects with an icon, the rest empty
  HarvestMenuEffect_s entries[kHarvestMenuEffects];    // +0x08
};

// A portrait row (40 bytes): its image, backdrop and cross elements, where the image and the backdrop rest, and the
// effect it shows (null for an empty row).
inline constexpr uint32_t kHarvestMenuRows = 5;
struct HarvestMenuPortraitRow_s {
  uiXuiHandle image;                     // +0x00
  uiXuiHandle backdrop;                  // +0x04
  uiXuiHandle cross;                     // +0x08 shown while the effect is on
  ml::mlVec imagePosition;               // +0x0C
  ml::mlVec backdropPosition;            // +0x18 the cross rests there too
  Ptr<HarvestMenuEffect_s> effect;       // +0x24
};

// The portraits (240 bytes at the menu's +628): five rows to a page; a page turn slides the rows by `slide`.
struct HarvestMenuPortraits_s {
  Ptr<HarvestMenu_s> menu;                             // +0x00
  uint32_t shown;                                      // +0x04 rows showing an effect
  HarvestMenuPortraitRow_s rows[kHarvestMenuRows];     // +0x08
  int32_t pageCount;                                   // +0xD0
  uint32_t page;                                       // +0xD4
  uint32_t turnTo;                                     // +0xD8
  int32_t turning;                                     // +0xDC
  ml::mlVec slide;                                     // +0xE0
  float slideProgress;                                 // +0xEC
};

// HistoryCursor (name proposed, 84 bytes at the menu's +540): the cursor over the portrait rows (cells, five to a row
// of the grid, one row), its icon spinning and sliding between cells, and the four cursor buttons.
struct HistoryCursor_s {
  Ptr<HarvestMenu_s> menu;                   // +0x00
  int32_t column;                            // +0x04 the cell it is on
  int32_t row;                               // +0x08
  int32_t toColumn;                          // +0x0C the cell it moves to
  int32_t toRow;                             // +0x10
  Ptr<HarvestMenuPortraitRow_s> cell;        // +0x14
  uiXuiHandle element;                       // +0x18 the "cursor_icon" element, hidden by ability 81
  Ptr<const void> texture;                   // +0x1C its open texture
  ml::mlVec position;                        // +0x20
  int32_t moving;                            // +0x2C
  ml::mlVec move;                            // +0x30
  float progress;                            // +0x3C
  float spin;                                // +0x40
  uiXuiHandle buttonLeft;                    // +0x44
  uiXuiHandle buttonRight;                   // +0x48
  uiXuiHandle buttonUp;                      // +0x4C
  uiXuiHandle buttonDown;                    // +0x50
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(HistoryAnimal_s) == 484 && offsetof(HistoryAnimal_s, avatar) == 480);
static_assert(sizeof(HistoryAnimal_List_Events_s) == 28 && sizeof(HistoryAnimal_Edit_Details_s) == 8);
static_assert(sizeof(HistoryTagCount_s) == 8 && offsetof(HistoryTagCounts_s, list) == 4);
static_assert(sizeof(HarvestMenuEffect_s) == 12 && sizeof(HarvestMenuEffects_s) == 68);
static_assert(sizeof(HarvestMenuPortraitRow_s) == 40 && offsetof(HarvestMenuPortraitRow_s, effect) == 36);
static_assert(sizeof(HarvestMenuPortraits_s) == 240 && offsetof(HarvestMenuPortraits_s, pageCount) == 208 && offsetof(HarvestMenuPortraits_s, slideProgress) == 236);
static_assert(sizeof(HistoryCursor_s) == 84 && offsetof(HistoryCursor_s, moving) == 44 && offsetof(HistoryCursor_s, spin) == 64);
#endif

// ---------------------------------------------------------------------------------------------------------------------
// The functions
// ---------------------------------------------------------------------------------------------------------------------

// HistoryAnimal.
const uiXuiSceneFuncs_s* HistoryAnimalGetFuncs();  // native only
int32_t HistoryAnimal__CreateInstance(uiXuiHandle object, void** out);
int32_t HistoryAnimal__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t HistoryAnimal__OnInit(HistoryAnimal_s* self, avatar::avatarInst_s* avatar);
uint32_t HistoryAnimal__OnNotifySelChanged(HistoryAnimal_s* self, uiXuiHandle list, const uiXuiNotifySelChanged_s* change, uint32_t* handled);
void HistoryAnimal__GameMessageHandler(HistoryAnimal_s* self, obj::objMsg_s* msg);
void uiXuiIngameHistoryAnimalRegisterClasses();

// HistoryAnimal_List_Events.
const uiXuiListFuncs_s* HistoryAnimal_List_EventsGetFuncs();  // native only
int32_t HistoryAnimal_List_Events__CreateInstance(uiXuiHandle object, void** out);
void* HistoryAnimal_List_Events__ScalarDeletingDestructor(void* self, uint32_t flags);
int32_t HistoryAnimal_List_Events__InitListItem(void* self, uint32_t index, uiXuiListItem_s* item);
int32_t HistoryAnimal_List_Events__GetItemCount(void* self);

// HistoryAnimal_Edit_Details.
const uiXuiElementFuncs_s* HistoryAnimal_Edit_DetailsGetFuncs();  // native only
int32_t HistoryAnimal_Edit_Details__CreateInstance(uiXuiHandle object, void** out);
void* HistoryAnimal_Edit_Details__scalar_deleting_dtor(void* self, uint32_t flags);
void HistoryAnimal_Edit_Details__ParseTextFromAvatar(HistoryAnimal_Edit_Details_s* self, avatar::avatarInst_s* avatar, uint32_t kind);
void meIterateTagCount(const requirements::requirementsMemory_s* event, HistoryTagCounts_s* counts);
void HistoryAnimal_Edit_Details___MeCountTags(HistoryAnimal_Edit_Details_s* self, char16_t* text, uint32_t size, const requirements::requirementsMemoryUnit_s* history, uint32_t kind, uint32_t count);

// HistoryCursor.
void HistoryCursor_meGetCellPosition(HistoryCursor_s* self, const HarvestMenuPortraitRow_s* cell, ml::mlVec* out);
void HistoryCursor_meSetCell(HistoryCursor_s* self, int32_t column, int32_t row);
void HistoryCursor_meMove(HistoryCursor_s* self, int32_t step);
void HistoryCursor_meTick(HistoryCursor_s* self, float step);

// HarvestMenu's parts.
void HarvestMenu___MeInitEffects(HarvestMenuEffects_s* effects, HarvestMenu_s* menu);
void HarvestMenu___MeInitPortraits(HarvestMenuPortraits_s* portraits, HarvestMenu_s* menu);
void HarvestMenu___MeTickPortraits(HarvestMenuPortraits_s* portraits, float seconds);
void HarvestMenu___MeSetPortraitsPage(HarvestMenuPortraits_s* portraits, uint32_t page);
void HarvestMenu___MeInitPages(HistoryCursor_s* cursor, HarvestMenu_s* menu);

}  // namespace detip::native::ui

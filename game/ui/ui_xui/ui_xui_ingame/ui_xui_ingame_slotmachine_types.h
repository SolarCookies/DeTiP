#pragma once

// ui_xui_ingame_slotmachine, native: the slot machine shop's scenes (stage 1 ui_xui_ingame_slotmachine.cpp and
// ui_xui_ingame_slotmachine/): its text panels (title, sale, section, item description, item price, balance), the
// cursor over its four reels and the sold out panel. Every one is a pinata scene drawn by hand (XuiClass_Scene's
// +0x160) that never takes the focus; offsets in the comments are the guest's, sizes asserted in 32 bit mode.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

struct JournalCursor_s;  // the journal's cursor (ui_xui_ingame_journal_types.h)

// SlotMachineTitle (476 bytes, scenes 38, 40 and 41): the title, section and item description panels share it and
// its table (vtbl_SlotMachineTitle 0x821589D8), one "text" child.
struct uiSlotMachineTitle_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle text;   // +472 "text"
};

// SlotMachineSale, SlotMachineItemPrice and SlotMachineBalance (480 bytes, scenes 39, 42 and 43): the panels of two
// children, a second element ("variation" or "staticText") and the "text".
struct uiSlotMachinePanel_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle second;  // +472 "variation" (sale) or "staticText" (item price, balance)
  uiXuiHandle text;    // +476 "text"
};

// SlotMachineCursor (500 bytes, scene 44, vtbl_SlotMachineCursor 0x82158798): a JournalCursor over the "cursor" child
// that moves over the four "Reel_%i" children.
inline constexpr uint32_t kSlotMachineReels = 4;
struct uiSlotMachineCursor_s {
  uiXuiScenePinata_s scene;
  Ptr<JournalCursor_s> cursor;             // +472 (72 bytes)
  uiXuiHandle cursorElement;               // +476 "cursor"
  uiXuiHandle reels[kSlotMachineReels];    // +480 "Reel_0" to "Reel_3"
  uint32_t column;                         // +496 the reel the cursor is on (the slot machine avatar moves it)
};

// SlotMachineSoldOut (480 bytes, scene 45, vtbl_SlotMachineSoldOut 0x82158838): one localised "text".
struct uiSlotMachineSoldOut_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle text;     // +472 "text"
  uint32_t unknown_1DC; // +476 cleared by OnInit
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiSlotMachineTitle_s) == 476 && sizeof(uiSlotMachinePanel_s) == 480);
static_assert(sizeof(uiSlotMachineCursor_s) == 500 && sizeof(uiSlotMachineSoldOut_s) == 480);
#endif

}  // namespace detip::native::ui

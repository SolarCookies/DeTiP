#pragma once

// ui_xui_ingame_slotmachine, native: the functions of the slot machine shop's scenes (stage 1
// ui_xui_ingame_slotmachine.cpp, ui_xui_ingame_slotmachine/ui_xui_ingame_slotmachine_cursor.cpp and
// ui_xui_ingame_slotmachine_soldout.cpp), each marked with its guest symbol where it is defined. The structs are in
// ui_xui_ingame_slotmachine_types.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_slotmachine_types.h"

namespace detip::native::ui {

// ui_xui_ingame_slotmachine.cpp: the text panels and their registration.
int32_t SlotMachineTitle__CreateInstance(uiXuiHandle object, void** out);
int32_t SlotMachineSale__CreateInstance(uiXuiHandle object, void** out);
int32_t SlotMachineSection__CreateInstance(uiXuiHandle object, void** out);
int32_t SlotMachineItemDesc__CreateInstance(uiXuiHandle object, void** out);
int32_t SlotMachineItemPrice__CreateInstance(uiXuiHandle object, void** out);
int32_t SlotMachineBalance__CreateInstance(uiXuiHandle object, void** out);
uint32_t SlotMachineTitle__OnInit(uiSlotMachineTitle_s* self);
uint32_t SlotMachineSale__OnInit(uiSlotMachinePanel_s* self);
uint32_t SlotMachineItemPrice__OnInit(uiSlotMachinePanel_s* self);
uint32_t SlotMachineBalance__OnInit(uiSlotMachinePanel_s* self);
void uiXuiIngameSlotMachineRegisterClasses();

// ui_xui_ingame_slotmachine/ui_xui_ingame_slotmachine_cursor.cpp: SlotMachineCursor.
int32_t SlotMachineCursor__CreateInstance(uiXuiHandle object, void** out);
uint32_t SlotMachineCursor__OnInit(uiSlotMachineCursor_s* self);
void SlotMachineCursor__OnDestroy(uiSlotMachineCursor_s* self);
void SlotMachineCursor__OnTick(uiSlotMachineCursor_s* self, float seconds);
uint32_t SlotMachineCursor__OnSetEnabled(uiSlotMachineCursor_s* self, uint32_t enabled);

// The scenes' fields the slot machine avatar reads inline (native only, ui_xui_ingame_slotmachine.cpp and
// ui_xui_ingame_slotmachine_cursor.cpp; the avatar holds each scene untyped): any of them's render texture (+392), a
// title, section or item description panel's text (+472), the sale panel's variation (+472) and the item price panel's
// text (+476); the cursor's JournalCursor (+472), its reel per column (+480) and its column (+496).
void* uiSlotMachineSceneGetTexture(const void* scene);
uiXuiHandle* uiSlotMachineTitleGetText(void* panel);
uiXuiHandle* uiSlotMachineSaleGetVariation(void* panel);
uiXuiHandle* uiSlotMachineItemPriceGetText(void* panel);
JournalCursor_s* uiSlotMachineCursorGetJournalCursor(const void* cursor);
uiXuiHandle uiSlotMachineCursorGetReel(const void* cursor, uint32_t column);
uint32_t* uiSlotMachineCursorGetColumn(void* cursor);

// ui_xui_ingame_slotmachine/ui_xui_ingame_slotmachine_soldout.cpp: SlotMachineSoldOut.
int32_t SlotMachineSoldOut__CreateInstance(uiXuiHandle object, void** out);
uint32_t SlotMachineSoldOut__OnInit(uiSlotMachineSoldOut_s* self);

}  // namespace detip::native::ui

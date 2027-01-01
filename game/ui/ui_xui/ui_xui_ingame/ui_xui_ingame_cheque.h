#pragma once

// ui_xui_ingame_cheque, native: Cheque's functions (each marked with its guest symbol where it is defined), and the
// focus hold clear the link files beside them (the cookie cutter size bar's OnInit, vtbl_CookieCutterSizebar +0x18).

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_cheque_types.h"

namespace detip::native::ui {

uint32_t Cheque__ClearFocusHold(uiXuiScene_s* self);
int32_t Cheque__CreateInstance(uiXuiHandle object, void** out);
uint32_t Cheque__OnInit(uiCheque_s* self, const uiChequeInit_s* init);
void Cheque__OnDestroy(uiCheque_s* self);
void Cheque__OnClosing(uiCheque_s* self);
void Cheque___MePayOut(uiCheque_s* self);
void Cheque__OnTick(uiCheque_s* self, float seconds);
void Cheque__GameMessageHandler(uiCheque_s* self, obj::objMsg_s* msg);

}  // namespace detip::native::ui

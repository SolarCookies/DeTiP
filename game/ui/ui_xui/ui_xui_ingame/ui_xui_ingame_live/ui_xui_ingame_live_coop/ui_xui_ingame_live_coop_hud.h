#pragma once

// ui_xui_ingame_live_coop_hud, native: CoOpHud's and CoOpHudCursor's functions (each marked with its guest symbol where
// it is defined). The competition hud builds on CoOpHud__OnInit, __MePopInputLock, __OnPress and __GameMessageHandler.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_types.h"

namespace detip::native::ui {

int32_t CoOpHud__CreateInstance(uiXuiHandle object, void** out);
void CoOpHud__MePopInputLock(uiCoOpHud_s* self);
uint32_t CoOpHud__OnPress(uiCoOpHud_s* self, uiXuiHandle control);
void CoOpHud__MeUpdateAbilities(uiCoOpHud_s* self, uint32_t on);
uint32_t CoOpHud__Activate(uiCoOpHud_s* self, cursor::cursorMarker_s* player);
void CoOpHudCursor__Init(uiCoOpHudCursor_s* self, uiCoOpHud_s* hud);
void CoOpHudCursor__Tick(uiCoOpHudCursor_s* self, float seconds);
uint32_t CoOpHudCursor__OnPress(uiCoOpHudCursor_s* self, uiXuiHandle control);
uint32_t CoOpHud__OnInit(uiCoOpHud_s* self, void* init);
void CoOpHud__GameMessageHandler(uiCoOpHud_s* self, obj::objMsg_s* msg);
void CoOpHud__Deactivate(uiCoOpHud_s* self);
void CoOpHud__OnTick(uiCoOpHud_s* self, float seconds);

// Defined in ui_xui_ingame_live/ui_xui_ingame_live_datatransfer.cpp, where stage 1 keeps it.
void CoOpHud__MeShowMessage(uiCoOpHud_s* self, uint32_t kind);

}  // namespace detip::native::ui

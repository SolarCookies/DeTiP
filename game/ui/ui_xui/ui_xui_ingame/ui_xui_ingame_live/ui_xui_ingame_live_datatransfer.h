#pragma once

// ui_xui_ingame_live_datatransfer, native: the data transfer scenes' functions (each marked with its guest symbol where
// it is defined). CoOpHud::_MeShowMessage, which stage 1 keeps in this file too, is declared in
// ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_datatransfer_types.h"

namespace detip::native::ui {

int32_t DataTransfer__CreateInstance(uiXuiHandle object, void** out);
int32_t DataTransferLong__CreateInstance(uiXuiHandle object, void** out);
uint32_t DataTransfer__OnInit(uiXuiScenePinata_s* self);
void DataTransfer__OnDestroy(uiXuiScenePinata_s* self);
uint32_t DataTransferLong__OnInit(uiDataTransferLong_s* self);
void DataTransferLong__OnDraw(uiDataTransferLong_s* self);
uint32_t DataTransferLong__MeShowNextTip(uiDataTransferLong_s* self);
void uiXuiIngameDataTransferRegisterClasses();

}  // namespace detip::native::ui

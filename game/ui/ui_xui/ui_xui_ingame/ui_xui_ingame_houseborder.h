#pragma once

// ui_xui_ingame_houseborder, native: the house border's functions (stage 1 ui_xui_ingame_houseborder.cpp), each marked
// with its guest symbol where it is defined.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_houseborder_types.h"

namespace detip::native::ui {

int32_t HouseBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t HouseBorder__OnInit(uiHouseBorder_s* self, const uiHouseBorderInit_s* init);
void HouseBorder__GameMessageHandler(uiHouseBorder_s* self, obj::objMsg_s* msg);
void HouseBorder__OnTick(uiHouseBorder_s* self, float seconds);
void HouseBorder__ReturnToGarden(uiHouseBorder_s* self);
void HouseBorder___MeAppearSweptIn(uiHouseBorder_s* self);
void HouseBorder___MeAppearSweptOut(uiHouseBorder_s* self);
void HouseBorder___MeDisappearSweptIn(uiHouseBorder_s* self);
void HouseBorder__OnDestroy(uiBorder_s* self);
void HouseBorder___MeLoadingFinished(uiBorder_s* self);

}  // namespace detip::native::ui

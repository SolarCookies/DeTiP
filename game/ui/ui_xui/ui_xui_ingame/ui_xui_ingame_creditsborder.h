#pragma once

// ui_xui_ingame_creditsborder, native: the credits border's functions (stage 1 ui_xui_ingame_creditsborder.cpp), each
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_creditsborder_types.h"

namespace detip::native::ui {

int32_t CreditsBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t CreditsBorder__OnInit(uiCreditsBorder_s* self, void* initData);
void CreditsBorder__OnDestroy(uiCreditsBorder_s* self);
void CreditsBorder___MeAppearSweptIn(uiCreditsBorder_s* self);
void CreditsBorder___MeLoadingFinished(uiCreditsBorder_s* self);
void CreditsBorder___MeFinished(uiCreditsBorder_s* self);

}  // namespace detip::native::ui

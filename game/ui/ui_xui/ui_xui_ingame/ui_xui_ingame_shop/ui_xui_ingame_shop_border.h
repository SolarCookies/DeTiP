#pragma once

// ui_xui_ingame_shop_border, native: the shop border's functions (stage 1 ui_xui_ingame_shop/ui_xui_ingame_shop_border.cpp),
// each marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_border_types.h"

namespace detip::native::ui {

// The shortcut the shop was entered by (the word at 0x83DBDC90 the border sets from the service kind: 0 a visit, 1 and
// 2 straight to a service). Native only.
int32_t* uiShopBorderGetShortcut();

int32_t ShopBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t ShopBorder__OnInit(uiShopBorder_s* self, const uiShopBorderInit_s* init);
void ShopBorder__OnDestroy(uiShopBorder_s* self);
void ShopBorder___MeSetSubstate(uiShopBorder_s* self, uint32_t substate);
void ShopBorder___MeAppearSweptIn(uiShopBorder_s* self);
void ShopBorder___MeLoadingFinished(uiShopBorder_s* self);
void ShopBorder___MeFinished(uiShopBorder_s* self);

}  // namespace detip::native::ui

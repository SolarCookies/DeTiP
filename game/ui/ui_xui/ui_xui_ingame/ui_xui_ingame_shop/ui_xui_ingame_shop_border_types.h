#pragma once

// ui_xui_ingame_shop_border, native: ShopBorder (vtbl_ShopBorder 0x821581E0, scene 85, 592 bytes), the shop's border
// scene (stage 1 ui_xui_ingame_shop/ui_xui_ingame_shop_border.cpp).

#include <cstddef>
#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"

namespace detip::native::ui {

// The block the shop border is opened with: the shop, its service kind and whether the other cursor opened it.
struct uiShopBorderInit_s {
  uint32_t shop;          // +0
  uint32_t service;       // +4
  uint32_t otherCursor;   // +8
};

// ShopBorder: the shop (its service scene is the scene unit of id shop + 36), its service kind (0 a plain shop, 1 or 2
// a service shop that shows its border at once), whether the service scene still loads, whether the other cursor
// opened it, and its substate.
struct uiShopBorder_s {
  uiBorder_s border;
  uint32_t shop;          // +572
  uint32_t service;       // +576
  uint32_t loading;       // +580
  uint32_t otherCursor;   // +584
  uint32_t substate;      // +588
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiShopBorder_s) == 592 && offsetof(uiShopBorder_s, substate) == 588);
#endif

}  // namespace detip::native::ui

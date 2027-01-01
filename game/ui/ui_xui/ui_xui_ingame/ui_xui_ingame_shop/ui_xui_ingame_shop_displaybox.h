#pragma once

// ui_xui_ingame_shop_displaybox, native: ShopDisplayBox's functions (each marked with its guest symbol where it is
// defined), and its table, which the crate's display box copies.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"

namespace detip::native::ui {

// vtbl_ShopDisplayBox (0x82158470), built on first use. Native only.
const uiShopDisplayBoxFuncs_s* ShopDisplayBoxGetFuncs();

int32_t ShopDisplayBox__CreateInstance(uiXuiHandle object, void** out);
uint32_t ShopDisplayBox__OnInit(uiShopDisplayBox_s* self, void* init);
void ShopDisplayBox__OnDestroy(uiShopDisplayBox_s* self);
void ShopDisplayBox__OnCloseHide(uiShopDisplayBox_s* self);
void ShopDisplayBox__OnTick(uiShopDisplayBox_s* self, float seconds);
void ShopDisplayBox__SetItemValue(uiShopDisplayBox_s* self, int32_t value);
void ShopDisplayBox__SetItemName(uiShopDisplayBox_s* self, const char16_t* name);
void ShopDisplayBox__ShowItemInfo(uiShopDisplayBox_s* self);
void ShopDisplayBox__SetAndShowSpeech(uiShopDisplayBox_s* box, pinataactor::pinataactorSpeechPhrase_s* speech);
uint32_t ShopDisplayBox__NoServiceViewOpen();
void ShopDisplayBox__MeSlide(uiShopDisplayBox_s* self, float seconds);

}  // namespace detip::native::ui

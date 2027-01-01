#pragma once

// ui_xui_ingame_shop_messagebox, native: ShopMessageBox's functions and the confirm sale box's init and message handler
// (each marked with its guest symbol where it is defined); the confirm sale box's CreateInstance is the store's
// (ui_xui_ingame_store.h).

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_messagebox_types.h"

namespace detip::native::ui {

// vtbl_ShopMessageBox (0x82158520) and the confirm sale box's (0x82159BC0), built on first use. Native only.
const uiXuiSceneFuncs_s* ShopMessageBoxGetFuncs();
const uiXuiSceneFuncs_s* StoreConfirmSaleGetFuncs();

int32_t ShopMessageBox__CreateInstance(uiXuiHandle object, void** out);
uint32_t ShopMessageBox__OnInit(uiShopMessageBox_s* self, void* init);
uint32_t ShopMessageBox__Show(uiShopMessageBox_s* self);
void ShopMessageBox__OnTick(uiShopMessageBox_s* self, float seconds);
uint32_t StoreConfirmSale__OnInit(uiStoreConfirmSale_s* self, const uiStoreConfirmSaleInit_s* init);
void ShopMessageBox__OnOpenShow(uiShopMessageBox_s* self);
void StoreConfirmSale__GameMessageHandler(uiStoreConfirmSale_s* self, obj::objMsg_s* msg);

}  // namespace detip::native::ui

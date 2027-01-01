#pragma once

// ui_xui_ingame_shop_accessoriser, native: the accessory shop's functions (each marked with its guest symbol where it is
// defined).

#include <cstdint>

#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_accessoriser_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

uiAccessoryAvatarViewer_s* AccessoryAvatarViewer__GetObjectFromHandle(uiXuiHandle handle);
int32_t AccessoryAvatarViewer__CreateInstance(uiXuiHandle object, void** out);
int32_t ShopAccessoriser__CreateInstance(uiXuiHandle object, void** out);
uint32_t ShopAccessoriser__OnInit(uiShopAccessoriser_s* self, const uiShopAccessoriserInit_s* init);
void ShopAccessoriser__MeUpdateCounter(uiShopAccessoriser_s* self, avatar::avatarInst_s* avatar);
void ShopAccessoriser__OnTransToFinished(uiShopAccessoriser_s* self);
void ShopAccessoriser__BuyAccessory(uiShopAccessoriser_s* self, uint32_t value);
void ShopAccessoriser__SellAccessory(uiShopAccessoriser_s* self, int32_t tag, uint32_t colour);
void* AccessoryAvatarViewer__vector_deleting_dtor(void* self, uint32_t flags);
void AccessoryAvatarViewer__AddAccessory(uiAccessoryAvatarViewer_s* viewer, int32_t tag, uint32_t colour);
void AccessoryAvatarViewer___MeCustomDraw(uiAccessoryAvatarViewer_s* self, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view);
void AccessoryAvatarViewer__OnAvatarCreated(uiXuiHandle handle, void* user);
void uiXuiIngameShopAccessoriserRegisterClasses();

// The animal a viewer shows (its avatar viewer's +388), which the slot machine shop reads inline (native only; the
// viewer's type is the ui's, which the shop's own headers do not take in).
avatar::avatarInst_s* uiAccessoryAvatarViewerGetAvatar(const uiAccessoryAvatarViewer_s* viewer);

}  // namespace detip::native::ui

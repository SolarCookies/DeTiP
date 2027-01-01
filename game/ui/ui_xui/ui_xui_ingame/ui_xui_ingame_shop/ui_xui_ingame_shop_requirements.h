#pragma once

// ui_xui_ingame_shop_requirements, native: ShopRequirements' functions (each marked with its guest symbol where it is
// defined).

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_requirements_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// The open requirements screen (the word at 0x83E9A1EC), null while none is. Native only.
uiShopRequirements_s*& ShopRequirementsOpen();

int32_t ShopRequirements__CreateInstance(uiXuiHandle object, void** out);
uint32_t ShopRequirements__OnInit(uiShopRequirements_s* self, const uiShopRequirementsInit_s* init);
void ShopRequirements__OnDestroy(uiShopRequirements_s* self);
void ShopRequirements__OnTick(uiShopRequirements_s* self, float seconds);
void ShopRequirements__GameMessageHandler(uiShopRequirements_s* self, obj::objMsg_s* msg);
void ShopRequirements__SetCursorStuff(uiShopRequirements_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void ShopRequirements_meSelectionChangeCallback(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);

}  // namespace detip::native::ui

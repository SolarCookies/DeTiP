#pragma once

// entity_avatar_pinata_bag, native: the bag's functions with native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined. A bag is an avatar::avatarInst_s; its own part is BagOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

struct uiBagDisplay_s;  // the BagDisplay XUI scene a bag shows its items on

}  // namespace detip::native::ui

namespace detip::native::entity {

// entity_avatar_pinata_bag.cpp
ui::uiBagDisplay_s* BagDisplay_GetObjectFromHandle(uint32_t handle);
void entityAvatarPinataBag_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataBagClassFuncGet();
uint32_t entityAvatarPinataBag_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataBag_meInstDestruct(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataBag_meInitItems(avatar::avatarInst_s* inst);
void entityAvatarPinataBag_meInitItem(avatar::avatarInst_s* inst, int32_t tag);
void entityAvatarPinataBag_meOnItemImageLoaded(void* bag, const uint8_t* aid, void* data);
const char16_t* entityAvatarPinataBagUpdateDisplay(avatar::avatarInst_s* inst, uint32_t index);
void entityAvatarPinataBag_meSetModelColourDisplacement(avatar::avatarInst_s* inst, const entityAvatarPinataBagItem_s* item);
void entityAvatarPinataBag_meSetMode(avatar::avatarInst_s* inst, int32_t mode);
void entityAvatarPinataBag_meInstTick(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataBag_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
void entityAvatarPinataBagInstall();  // native only: the getter put on the native object factory
void entityAvatarPinataBagSetOpening(int32_t bag);  // native only: the added bag the next bag is made as, 0 for its own
bool entityAvatarPinataBagHasItems(int32_t bag);    // native only: whether the host unlocked anything an added bag holds

// entity_avatar_pinata_bag_place.cpp
avatar::avatarInst_s* entityAvatarPinataBag_meCreateRealAvatar(avatar::avatarInst_s* inst, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t fromShop, uint32_t trapBait, avatar::avatarInst_s* target);
void entityAvatarPinataBag_meCreateHiddenAvatar(avatar::avatarInst_s* inst);
void entityAvatarPinataBag_meSetCalloutFromTag(avatar::avatarInst_s* inst, int32_t tag);
int32_t entityAvatarPinataBag_meGetItemPriceFromTag(int32_t tag);
void entityAvatarPinataBag_meDebitPlayerForItem(int32_t tag);
void entityAvatarPinataBagSetTargetEx(avatar::avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t force);
void entityAvatarPinataBag_meShowPlaceReason(avatar::avatarInst_s* inst, uint32_t reason, uint32_t a);
void entityAvatarPinataBag_meUpdatePlaceAbility(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataBag_meGetItemSortGroup(int32_t tag);
int32_t entityAvatarPinataBag_meCompareItemPrices(const void* a, const void* b);
int32_t entityAvatarPinataBag_meCompareItems(const void* a, const void* b);
uint32_t meCanPlaceItem(avatar::avatarInst_s* inst, uint32_t* placeable, uint32_t* rotate, uint32_t checkBudget);

}  // namespace detip::native::entity

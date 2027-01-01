#pragma once

// entity_avatar_pinata_shopkeeper, native: the shop keeper's functions with native versions. Each is marked with its
// guest symbol where it is defined. A keeper is an avatar::avatarInst_s; its own part is ShopKeeperOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_shopkeeper/entity_avatar_pinata_shopkeeper_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::entity {

// entity_avatar_pinata_shopkeeper.cpp
obj::objFunc_s* entityAvatarPinataShopKeeperClassFuncGet();
void entityAvatarPinataShopKeeper_meGetSize(obj::objSizeInfo_s* sizeInfo);  // native only: the guest's table shares the camera target's
uint32_t entityAvatarPinataShopKeeper_meInstConstruct(avatar::avatarInst_s* keeper);
uint32_t j__pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
int32_t entityAvatarPinataShopKeeper_meInstDraw(avatar::avatarInst_s* keeper, const scene::sceneObjDrawParams_s* params);
const void* entityAvatarPinataShopKeeperSetMode(avatar::avatarInst_s* keeper, int32_t mode);
void entityAvatarPinataShopKeeper_meInstTick(avatar::avatarInst_s* keeper);
void entityAvatarPinataShopKeeperInstall();  // native only: the getter put on the native object factory
int32_t* entityAvatarPinataShopKeeperGetMode(avatar::avatarInst_s* keeper);  // native only: +3776, read inline by the shops
Ptr<avatar::avatarInst_s>* entityAvatarPinataShopKeeperGetPartner(avatar::avatarInst_s* keeper);  // native only: +3788

}  // namespace detip::native::entity

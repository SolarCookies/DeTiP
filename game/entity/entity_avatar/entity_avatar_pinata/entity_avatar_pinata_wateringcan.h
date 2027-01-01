#pragma once

// entity_avatar_pinata_wateringcan, native: the watering can's functions, each marked with its guest symbol where it is
// defined (entity_avatar_pinata_wateringcan.cpp). A can is an avatar::avatarInst_s; its own part is WateringCanOf(avatar).
//
// Native only and unmarked: entityAvatarPinataWateringCanInstall, which puts the class's getter on the native object
// factory and its _Serialise on its node type.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::scene {

struct sceneObjDrawParams_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityAvatarPinataWateringCan_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataWateringCanClassFuncGet();
uint32_t entityAvatarPinataWateringCan_meInstConstruct(avatar::avatarInst_s* can, const obj::objParams_s* params);
void entityAvatarPinataWateringCan_meInstDestruct(avatar::avatarInst_s* can);
int32_t entityAvatarPinataWateringCan_meInstDraw(avatar::avatarInst_s* can, const scene::sceneObjDrawParams_s* params);
void entityAvatarPinataWateringCan_meInstTick(avatar::avatarInst_s* can);
uint32_t entityAvatarPinataWateringCan_meInstMessage(avatar::avatarInst_s* can, obj::objMsg_s* msg);
uint32_t entityAvatarPinataWateringCan_meSetMode(avatar::avatarInst_s* can, int32_t mode);
void meDarkenGround(avatar::avatarInst_s* can, uint32_t strong);
int32_t entityAvatarPinataWateringCanInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* can);
uint32_t entityAvatarPinataWateringCan_meUpdateInterface(avatar::avatarInst_s* can);

void entityAvatarPinataWateringCanInstall();

}  // namespace detip::native::entity

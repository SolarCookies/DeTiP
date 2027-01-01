#pragma once

// entity_avatar_pinata_lifesweet, native: the life sweet's functions with native versions. Each is marked with its
// guest symbol where it is defined. A life sweet is an avatar::avatarInst_s; its own part is LifeSweetOf(avatar). Its
// table also holds net sync functions of the sweet's files (entity_avatar_pinata_sweet.h).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_lifesweet.cpp
void entityAvatarPinataLifeSweet_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataLifeSweetClassFuncGet();
void entityAvatarPinataLifeSweetClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
uint32_t entityAvatarPinataLifeSweet_meInstConstruct(avatar::avatarInst_s* sweet, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataLifeSweet_meInstDestruct(avatar::avatarInst_s* sweet);
void entityAvatarPinataLifeSweet_meInstTick(avatar::avatarInst_s* sweet);
uint32_t entityAvatarPinataLifeSweet_meInstMessage(avatar::avatarInst_s* sweet, obj::objMsg_s* msg);
void entityAvatarPinataLifeSweetEaten(avatar::avatarInst_s* sweet, avatar::avatarInst_s* eater);
int32_t entityAvatarPinataLifeSweetInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* sweet);
void entityAvatarPinataLifeSweetInstall();  // native only: the getter put on the native object factory

// entity_avatar_pinata_lifesweet_netsync.cpp
uint32_t _entityAvatarPinataLifeSweetNetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataLifeSweetNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataLifeSweetNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_lifesweet_donetsync.cpp
uint32_t _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataLifeSweetDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataLifeSweetDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_lifesweet_dov2netsync.cpp (its unpack, which the sweet's table holds as well, is declared in
// entity_avatar_pinata_sweet.h)
uint32_t _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataLifeSweetDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataLifeSweetDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity

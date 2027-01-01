#pragma once

// entity_avatar_pinata_sweet, native: the sweet's functions with native versions, and the net sync functions the sweet
// and the life sweet share. Each is marked with its guest symbol where it is defined. A sweet is an
// avatar::avatarInst_s; its own part is SweetOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_sweet.cpp
void entityAvatarPinataSweet_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataSweetClassFuncGet();
void entityAvatarPinataSweetClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
uint32_t entityAvatarPinataSweet_meInstConstruct(avatar::avatarInst_s* sweet, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataSweet_meInstDestruct(avatar::avatarInst_s* sweet);
void entityAvatarPinataSweet_meInstTick(avatar::avatarInst_s* sweet);
uint32_t entityAvatarPinataSweet_meInstMessage(avatar::avatarInst_s* sweet, obj::objMsg_s* msg);
void entityAvatarPinataSweetEaten(avatar::avatarInst_s* sweet, avatar::avatarInst_s* eater);
int32_t entityAvatarPinataSweetInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* sweet);
void entityAvatarPinataSweetInstall();  // native only: the getter put on the native object factory
// A sweet's data (its part's supportPinataAvatarSweet_s, +3776 of the avatar), which a spawned sweet's initial action is
// set on; the guest reads it inline. Native only.
support::supportPinataAvatarSweet_s* entityAvatarPinataSweetGetSweetData(avatar::avatarInst_s* sweet);

// entity_avatar_pinata_sweet_netsync.cpp
void _entityAvatarPinataLifeSweetNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _entityAvatarPinataSweetNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataSweetNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataSweetNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void j_supportPinataAvatarSweetNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataSweetNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_sweet_donetsync.cpp
void _entityAvatarPinataLifeSweetDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
void j_pinataavatarInstTick(avatar::avatarInst_s* avatar);
uint32_t _entityAvatarPinataSweetDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataSweetDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataSweetDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_sweet_dov2netsync.cpp
uint32_t _entityAvatarPinataSweetDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataSweetDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataSweetDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet_dov2netsync.cpp: the version 2 unpack both sweets'
// tables hold.
void _entityAvatarPinataLifeSweetDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::entity

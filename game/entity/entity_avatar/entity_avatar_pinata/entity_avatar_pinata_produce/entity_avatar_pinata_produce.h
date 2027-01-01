#pragma once

// entity_avatar_pinata_produce, native: the produce's functions by the source file they mirror, each marked with its
// guest symbol where it is defined. A produce is an avatar::avatarInst_s; its own part is ProduceOf(avatar).
//
// Native only and unmarked:
// - entityAvatarPinataProduceInstall, which puts the class's getter on the native object factory and its _Serialise
//   on its node type.
// - entityAvatarPinataProduceInsertFoodSource(produce, scene), the food source the net sync creates make in a scene's
//   garden (inlined in the original), so the net sync files need no scene structures.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_produce.cpp
void entityAvatarPinataProduce_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataProduceClassFuncGet();
void entityAvatarPinataProduceClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
uint32_t entityAvatarPinataProduce_meInstConstruct(avatar::avatarInst_s* produce, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataProduce_meInstDestruct(avatar::avatarInst_s* produce);
void entityAvatarPinataProduce_meUnSquash(avatar::avatarInst_s* produce);
uint32_t entityAvatarPinataProduce_meHandleSceneInsertMsg(avatar::avatarInst_s* produce, obj::objMsg_s* msg);
void entityAvatarPinataProduce_meSetProduceAbilities(avatar::avatarInst_s* produce, uint32_t on, uint32_t eatable, uint32_t extra);
void entityAvatarPinataProduceSetColourTexture(avatar::avatarInst_s* produce);
void entityAvatarPinataProduce_meInstTick(avatar::avatarInst_s* produce);
void entityAvatarPinataProduceSetMode(avatar::avatarInst_s* produce, int32_t mode);
void entityAvatarPinataProduce_meHandleSetOwnerMsg(avatar::avatarInst_s* produce, obj::objMsg_s* msg);
uint32_t entityAvatarPinataProduce_meInstMessage(avatar::avatarInst_s* produce, obj::objMsg_s* msg);
int32_t entityAvatarPinataProduceInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* produce);

void entityAvatarPinataProduceInstall();
void entityAvatarPinataProduceInsertFoodSource(avatar::avatarInst_s* produce, app::appScene_s* scene);

// entity_avatar_pinata_produce/entity_avatar_pinata_produce_donetsync.cpp
uint32_t _entityAvatarPinataProduceDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataProduceDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataProduceDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataProduceDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_produce/entity_avatar_pinata_produce_dov2netsync.cpp
uint32_t _entityAvatarPinataProduceDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataProduceDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataProduceDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataProduceDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_produce/entity_avatar_pinata_produce_netsync.cpp
uint32_t _entityAvatarPinataProduceNetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataProduceNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataProduceNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataProduceNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataProduceNetSyncSendMode(avatar::avatarInst_s* produce, int32_t mode);

}  // namespace detip::native::entity

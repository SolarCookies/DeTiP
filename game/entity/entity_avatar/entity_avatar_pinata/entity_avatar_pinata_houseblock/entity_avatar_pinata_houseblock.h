#pragma once

// entity_avatar_pinata_houseblock, native: the house block's functions, by the source file they mirror. Each is marked
// with its guest symbol where it is defined. A house block is an avatar::avatarInst_s; its own part is
// HouseBlockOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_houseblock.cpp
void entityAvatarPinataHouseBlock_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataHouseBlockClassFuncGet();
uint32_t entityAvatarPinataHouseBlock_meInstConstruct(avatar::avatarInst_s* block, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataHouseBlock_meInstDestruct(avatar::avatarInst_s* block);
void entityAvatarPinataHouseBlock_meLoadHouseBundles(avatar::avatarInst_s* block, uint32_t forceSync);
avatar::avatarInst_s* entityAvatarPinataHouseBlock_meCreateHouse(avatar::avatarInst_s* block, uint32_t real);
void entityAvatarPinataHouseBlock_meCreateDummyPinataHouse(avatar::avatarInst_s* block);
void entityAvatarPinataHouseBlock_meRemoveDummyPinataHouse(avatar::avatarInst_s* block);
uint32_t entityAvatarPinataHouseBlock_meOnImpact(avatar::avatarInst_s* block);
void entityAvatarPinataHouseBlockSetMode(avatar::avatarInst_s* block, uint32_t mode);
void entityAvatarPinataHouseBlock_meSpawnSmoke(avatar::avatarInst_s* avatar, const char* aid, const ml::mlVec* pos);
void entityAvatarPinataHouseBlock_meAffectAStar(avatar::avatarInst_s* block, uint32_t affect);
void entityAvatarPinataHouseBlock_meSetUpCounter(avatar::avatarInst_s* block);
int32_t entityAvatarPinataHouseBlockInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* block);
void entityAvatarPinataHouseBlock_meStartAnimation(avatar::avatarInst_s* block);
void entityAvatarPinataHouseBlock_meSetSwitches(avatar::avatarInst_s* block);
void entityAvatarPinataHouseBlock_meDestroyAllHitContacts(avatar::avatarInst_s* block, app::appScene_s* scene, avatar::avatarInst_s* dummy);
void entityAvatarPinataHouseBlock_meInstTick(avatar::avatarInst_s* block);
uint32_t entityAvatarPinataHouseBlock_meInstMessage(avatar::avatarInst_s* block, obj::objMsg_s* msg);
void entityAvatarPinataHouseBlock_mePutDownHouseBlock(avatar::avatarInst_s* block);

// entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_netsync.cpp
uint32_t _entityAvatarPinataHouseBlockNetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataHouseBlockNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataHouseBlockNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataHouseBlockNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataHouseBlockNetSyncSendMode(avatar::avatarInst_s* block);
void entityAvatarPinataHouseBlockNetSyncSendApproved(avatar::avatarInst_s* block);

// The create params' size (native only, unmarked): the guest's table points at the fertiliser pile's function
// (8233CD68, 320 bytes), which natively reports the pile's own structure, so the block reports its own.
uint32_t entityAvatarPinataHouseBlockNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity

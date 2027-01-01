#pragma once

// entity_avatar_pinata_home, native: a pinata home's functions, by the stage 1 file they mirror. Each is marked with its
// guest symbol where it is defined. A home is an avatar::avatarInst_s; its own part is HomeOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsManagerUnit_s;

}  // namespace detip::native::stats

namespace detip::native::platform::online {

struct liveMsg_s;

}  // namespace detip::native::platform::online

namespace detip::native::entity {

// entity_avatar_pinata_home.cpp
void entityAvatarPinataHome_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataHomeClassFuncGet();
void entityAvatarPinataHomeClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
uint32_t entityAvatarPinataHome_meCheckVacancies(avatar::avatarInst_s* home, avatar::avatarInst_s* animal, int32_t needed);
uint32_t entityAvatarPinataHomeCheckOut(avatar::avatarInst_s* home, avatar::avatarInst_s* animal, uint32_t leave);
void meUpdateJuiceDisplayList(avatar::avatarInst_s* home);
void entityAvatarPinataHome_meSetXZ(avatar::avatarInst_s* home, const ml::mlVec* pos, const ml::mlRot_s* pyr);
avatar::avatarInst_s* entityAvatarPinataHomeGetBedOccupant(avatar::avatarInst_s* home, uint32_t bed);
int32_t entityAvatarPinataHouseGetBusyA(const avatar::avatarInst_s* house);
int32_t entityAvatarPinataHouseGetBusyB(const avatar::avatarInst_s* house);
void entityAvatarPinataHome_meInstDestruct(avatar::avatarInst_s* home);
void entityAvatarPinataHome_meAffectAStar(avatar::avatarInst_s* home, uint32_t blocks);
void entityAvatarPinataHomeReserveBed(avatar::avatarInst_s* home, avatar::avatarInst_s* animal);
void entityAvatarPinataHomeSetMatingByUser(avatar::avatarInst_s* home, uint32_t byUser, const obj::gameIdComplete_s* controller);
uint32_t entityAvatarPinataHomeGetMatingSceneControllerId(const avatar::avatarInst_s* home, obj::gameIdComplete_s* out);
void entityAvatarPinataHome_meStartLocatorEmitter(avatar::avatarInst_s* home);
void entityAvatarPinataHome_meTickProduceFlyFx(avatar::avatarInst_s* home);
uint32_t entityAvatarPinataHome_meInstConstruct(avatar::avatarInst_s* home, const obj::objParams_s* params, int32_t serialising);
void entityAvatarPinataHome_meInstTick(avatar::avatarInst_s* home);
uint32_t entityAvatarPinataHome_meInstMessage(avatar::avatarInst_s* home, obj::objMsg_s* msg);
void entityAvatarPinataHomeSetMode(avatar::avatarInst_s* home, int32_t mode);
void entityAvatarPinataHome_meCreateProduceFlyFx(avatar::avatarInst_s* home, uint32_t landing);
void entityAvatarPinataHome_meCreateProduceHitFx(avatar::avatarInst_s* home, const ml::mlVec* pos);
void entityAvatarPinataHome_meCreateProduce(avatar::avatarInst_s* home, const ml::mlVec* pos);
int32_t entityAvatarPinataHomeInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* home);

// The home's fields other modules read and write inline (native only; the scene controls' pending headers declare
// them): a romance going on inside (matingRoomBusy), the mating marks cleared (the mating user and the mating scene
// controller's id), its stats unit, a resident and the door timer's bits.
uint32_t* entityAvatarPinataHomeGetMating(avatar::avatarInst_s* home);
void entityAvatarPinataHomeClearMatingMarks(avatar::avatarInst_s* home);
stats::statsManagerUnit_s* entityAvatarPinataHomeGetStatsUnit(const avatar::avatarInst_s* home);
avatar::avatarInst_s* entityAvatarPinataHomeGetResident(const avatar::avatarInst_s* home, uint32_t index);
uint32_t entityAvatarPinataHomeGetDoorTimerWord(const avatar::avatarInst_s* home);

// The same for the egg (entity_avatar_pinata_egg_pending.h): the romance going on inside (matingRoomBusy, +3832) and
// whether the egg's spot is taken (eggPositionUsed, +3836).
uint32_t* entityAvatarPinataHomeGetMatingRoomBusy(avatar::avatarInst_s* home);
uint32_t* entityAvatarPinataHomeGetEggPositionUsed(avatar::avatarInst_s* home);
int32_t* entityAvatarPinataGetTargetNodes(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataGetTargetNodeCount(avatar::avatarInst_s* avatar);

// entity_avatar_pinata_home/entity_avatar_pinata_home_donetsync.cpp
uint32_t _entityAvatarPinataHomeDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataHomeDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataHomeDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataHomeDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_home/entity_avatar_pinata_home_netsync.cpp
uint32_t _entityAvatarPinataHomeNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataHomeNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataHomeNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataHomeNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataHomeNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataHomeNetSyncPatchupCallback(avatar::avatarInst_s* resident, const obj::gameIdComplete_s* id, void* home);
void entityAvatarPinataHomeNetSyncSendAnimalEntered(avatar::avatarInst_s* home, avatar::avatarInst_s* animal);
void entityAvatarPinataHomeNetSyncHandleAnimalEntered(avatar::avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataHomeNetSyncSendAnimalLeft(avatar::avatarInst_s* home, avatar::avatarInst_s* animal);
void entityAvatarPinataHomeNetSyncHandleAnimalLeft(avatar::avatarInst_s* animal, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataHomeNetSyncSendResidentsRequest(avatar::avatarInst_s* home);
void entityAvatarPinataHomeNetSyncHandleResidentsRequest(avatar::avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataHomeNetSyncHandleResidents(avatar::avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataHomeNetSyncSendMode(avatar::avatarInst_s* home, int32_t mode, avatar::avatarInst_s* produce);
void entityAvatarPinataHomeNetSyncHandleMode(avatar::avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataHomeNetSyncProduceCreatedCallback(avatar::avatarInst_s* produce, const obj::gameIdComplete_s* id, void* home);

}  // namespace detip::native::entity

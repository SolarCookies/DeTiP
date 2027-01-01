#pragma once

// entity_avatar_pinata_fence, native: the fence's functions, by the source file they mirror. Each is marked with its
// guest symbol where it is defined. A fence is an avatar::avatarInst_s; its own part is FenceOf(avatar).
//
// Stage 1 gives most of the fence's functions the bare names its source map has (meSetXZ, meAffectAStar and the like),
// which other classes use too, so natively they live in entity::fence. The egg's dino and dragon serialisers, which
// the source map puts in the fence's version 1 net sync file, are declared here with that file.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::scene {

struct sceneObjDrawParams_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::platform::online {

struct liveMsg_s;

}  // namespace detip::native::platform::online

namespace detip::native::entity {

struct entityAvatarPinataEggDino_s;    // the egg's dino part (the egg's types)
struct entityAvatarPinataEggDragon_s;  // the egg's dragon part (the egg's types)

// entity_avatar_pinata_fence.cpp
void entityAvatarPinataFence_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataFenceClassFuncGet();
void entityAvatarPinataFence_meInstDestruct(avatar::avatarInst_s* inst);
void entityAvatarPinataFence_meSetPostSwitches(avatar::avatarInst_s* inst);
void entityAvatarPinataFenceSetMode(avatar::avatarInst_s* inst, int32_t mode);
void entityAvatarPinataFenceClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
uint32_t entityAvatarPinataFence_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataFence_meInstTick(avatar::avatarInst_s* inst);
int32_t entityAvatarPinataFenceInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataFence_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);

// The fence's accessors other modules read its fields through (native only, unmarked; entity_mind_pinata_animal).
garden::gardenMain_s* entityAvatarPinataFenceGetGarden(const avatar::avatarInst_s* fence);
int32_t entityAvatarPinataFenceGetStatsIsGate(const avatar::avatarInst_s* fence);
int32_t entityAvatarPinataFenceGetState(const avatar::avatarInst_s* fence);
uint32_t entityAvatarPinataFenceGetDir(const avatar::avatarInst_s* fence);
const ml::mlVec* entityAvatarPinataFenceGetPos(const avatar::avatarInst_s* fence);
uint32_t entityAvatarPinataFenceGetIsDouble(const avatar::avatarInst_s* fence);
avatar::avatarInst_s* entityAvatarPinataFenceGetSubGate(const avatar::avatarInst_s* fence);

// entity_avatar_pinata_fence/entity_avatar_pinata_fence_donetsync.cpp
uint32_t _entityAvatarPinataFenceDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataFenceDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataFenceDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataFenceDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataFenceDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
int32_t entityAvatarPinataEggDino_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataEggDino_s* dino);
int32_t entityAvatarPinataEggDragon_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataEggDragon_s* dragon);

// entity_avatar_pinata_fence/entity_avatar_pinata_fence_dov2netsync.cpp
uint32_t _entityAvatarPinataFenceDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_fence/entity_avatar_pinata_fence_netsync.cpp
uint32_t _entityAvatarPinataFenceNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataFenceNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataFenceNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataFenceNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataFenceNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataFenceNetSyncSendGateRequest(avatar::avatarInst_s* fence, uint32_t open);
void entityAvatarPinataFenceNetSyncHandleRequest(avatar::avatarInst_s* fence, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataFenceNetSyncSendGateSwing(avatar::avatarInst_s* fence, uint32_t open, uint32_t flag);
void entityAvatarPinataFenceNetSyncHandleSwing(avatar::avatarInst_s* fence, platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity

namespace detip::native::entity::fence {

// entity_avatar_pinata_fence.cpp
uint32_t meGetGateAxis(const avatar::avatarInst_s* inst);
void meGetGateWp(const avatar::avatarInst_s* inst, ml::mlVec* out);
void meAdjustPostsForPickedUpCount(avatar::avatarInst_s* inst);
void meAdjustPanelsForPickedUpCount(avatar::avatarInst_s* inst);
int32_t j_pinataavatarInstDraw(avatar::avatarInst_s* inst, const scene::sceneObjDrawParams_s* drawParams);
void meHandleActionExecuteMsg(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
uint32_t meGetCanPlaceHere(avatar::avatarInst_s* inst, const ml::mlVec* pos);
void meTickGateCheckPosts(avatar::avatarInst_s* inst);
void meGateCollisionDataInit(avatar::avatarInst_s* inst, entityAvatarPinataFenceGateData_s* gate);
void meSwingDirDataInit(entityAvatarPinataFenceSwingData_s* swing, const entityAvatarPinataFenceGateData_s* gate, int32_t mode);
uint32_t meGetSwingDirFavourability(const entityAvatarPinataFenceSwingData_s* swing);
uint32_t meTryOpenOrClose(avatar::avatarInst_s* inst, const void* data, int32_t mode);
void meAddGate(avatar::avatarInst_s* inst);
void meRemoveGate(avatar::avatarInst_s* inst);
void meSetXZ(avatar::avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* rot);
uint32_t meGetActionResponse(avatar::avatarInst_s* inst, uint32_t action, float* favour);
uint32_t meGetMovePosRot(avatar::avatarInst_s* inst, const ml::mlVec* pos, ml::mlVec* outPos, const ml::mlRot_s* rot, ml::mlRot_s* outRot, uint32_t unchecked);
uint32_t meOnImpact(avatar::avatarInst_s* inst, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
void meAffectAStar(avatar::avatarInst_s* inst, uint32_t on);
void meOnSceneInsertAStar(avatar::avatarInst_s* inst, uint32_t on);
void meSnapToGardenEdge(avatar::avatarInst_s* inst, garden::gardenMain_s* garden);
void mePostSerialise(avatar::avatarInst_s* inst);
void meSetDoubleGateSwitches(avatar::avatarInst_s* inst);
void meAStarPPUpdateSolidEndPositions(avatar::avatarInst_s* inst, uint32_t on);

// entity_avatar_pinata_fence/entity_avatar_pinata_fence_dov2netsync.cpp
obj::objInst_s* j_pinataavatarDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity::fence

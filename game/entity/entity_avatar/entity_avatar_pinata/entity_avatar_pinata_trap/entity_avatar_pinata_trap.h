#pragma once

// entity_avatar_pinata_trap, native: the traps' functions and the toys' functions stage 1 keeps in
// entity_avatar_pinata_trap.cpp. Each is marked with its guest symbol where it is defined. A trap and a toy are
// avatar::avatarInst_s; their own parts are TrapOf(avatar) and ToyOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_trap.cpp: the trap.
obj::objFunc_s* entityAvatarPinataTrapClassFuncGet();
uint32_t entityAvatarPinataTrap_meInstConstruct(avatar::avatarInst_s* trap, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataTrap_meInstTick(avatar::avatarInst_s* trap);
uint32_t entityAvatarPinataTrap_meInstMessage(avatar::avatarInst_s* trap, obj::objMsg_s* msg);
void entityAvatarPinataTrap_meSetMode(avatar::avatarInst_s* trap, int32_t mode);
void entityAvatarPinataTrap_meHandleActionExecuteMessage(avatar::avatarInst_s* trap, obj::objMsg_s* msg);

// The trap's sizes (native only: the guest's table holds the camera target's meGetSize, 8231FB10, which reports the same
// sizes there).
void entityAvatarPinataTrap_meGetSize(obj::objSizeInfo_s* sizeInfo);

// entity_avatar_pinata_trap.cpp: the toy.
void entityAvatarPinataToy_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataToyClassFuncGet();
int32_t entityAvatarPinataToyTrain_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyTrain_s* train);
float entityAvatarPinataToySnapYaw(float yaw, uint32_t* snapped);
void entityAvatarPinataToySnapRotation(avatar::avatarInst_s* toy);
uint32_t entityAvatarPinataToy_meGetMovePosRot(avatar::avatarInst_s* toy, uint32_t a, ml::mlVec* pos, uint32_t b, uint32_t c, int32_t keep);
uint32_t entityAvatarPinataToyIsOnSurface(avatar::avatarInst_s* toy, const ml::mlVec* pos);
int32_t entityAvatarPinataToyCanBePlayedWith(avatar::avatarInst_s* toy, avatar::avatarInst_s* actor, void* toyData);
uint32_t entityAvatarPinataToyQueryPlay(avatar::avatarInst_s* toy, avatar::avatarInst_s* other);
void entityAvatarPinataToyTickReaction(avatar::avatarInst_s* toy);
void entityAvatarPinataToy_meInstDestruct(avatar::avatarInst_s* toy);
void entityAvatarPinataToySetAbilities(avatar::avatarInst_s* toy, uint32_t allowed);
void entityAvatarPinataToySetMode(avatar::avatarInst_s* toy, uint32_t below);
void entityAvatarPinataToyFinishSquash(avatar::avatarInst_s* toy);
void entityAvatarPinataToySetPlayAction(avatar::avatarInst_s* toy, uint32_t on);
void entityAvatarPinataToySetActions(avatar::avatarInst_s* toy, uint32_t above);
void entityAvatarPinataToy_meInstTick(avatar::avatarInst_s* toy);
void entityAvatarPinataToyTrainSetSpeed(avatar::avatarInst_s* toy, avatar::avatarInst_s* avatar);
void entityAvatarPinataToyTrainSetState(avatar::avatarInst_s* toy, int32_t state, int32_t force);
uint32_t entityAvatarPinataToyTrainFindBlocker(avatar::avatarInst_s* toy, const stats::statsAvatarToy_s* stats, scene::sceneObjHitWorkspace_s* hit, int32_t count, const ml::mlVec* from, const ml::mlRot_s* rot, avatar::avatarInst_s** out);
uint32_t entityAvatarPinataToyTrainIsBlocked(avatar::avatarInst_s* toy, uint32_t otherwise, avatar::avatarInst_s** out);
avatar::avatarInst_s* entityAvatarPinataToyTrainFindAdjacentTrain(avatar::avatarInst_s* toy);
void entityAvatarPinataToyTrainTickSweetDrop(avatar::avatarInst_s* toy);
uint32_t entityAvatarPinataToy_meInstConstruct(avatar::avatarInst_s* toy, const obj::objParams_s* params, int32_t loading);
int32_t entityAvatarPinataToyInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* toy);
uint32_t entityAvatarPinataToy_meInstMessage(avatar::avatarInst_s* toy, obj::objMsg_s* msg);

// The toy's fields other modules read inline (native only; the body's and the scene controls' pending headers declare
// them): its stats data (the first toy record, null without a stats unit) and its pod.
void* entityAvatarPinataToyGetFirstToy(const avatar::avatarInst_s* toy);
void* entityAvatarPinataToyGetActions(const avatar::avatarInst_s* toy);

}  // namespace detip::native::entity

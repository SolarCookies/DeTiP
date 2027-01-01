#pragma once

// actor body, native: the functions of an actor's body, its move controller, its body states and the actor's own anim
// event handler that have native versions, by the source file they mirror. Each is marked with its guest symbol where
// it is defined.
//
// The body, move and state classes plug into the native obj module: each ClassFuncGet fills a function table of host
// functions on its first call (the getters are handed to the class table with the other actor classes').
//
// Not native, and why:
// - The move class's size getter is a function the linker shares with other classes (0x8220DAB0, 112 and 192 bytes on
//   the guest); its native stand in, actorMove_meGetSize, is unmarked.

#include <cstdint>

#include "game/actor/actor_body_types.h"

namespace detip::native::avatar {

struct dbOpCodeRunTime_s;  // what an effect's op codes are run with

}  // namespace detip::native::avatar

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::actor {

// actor_anim/actor_anim_event.cpp
uint32_t actorAnimEventHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);

// actor_body/actor_body_anim.cpp
const anim::animTableEntry_s* actorBodyAnimGetAnimTableEntry(actorBodyInst_s* body, const char* name);
const anim::animTableEntry_s* actorBodyAnimSetAnim(actorBodyInst_s* body, const char* name);
const anim::animTableEntry_s* actorBodyAnimSetAnimSafe(actorBodyInst_s* body, const char* name);
void actorBodyAnimSetAnimFromTableEntry(actorBodyInst_s* body, const anim::animTableEntry_s* entry);
void actorBodyAnimUpdateSyncAvatar(actorBodyInst_s* body);
void actorBodyAnimSyncAvatarSyncCycle(actorBodyInst_s* body);
void actorBodyAnim_meDecideIfPerchable(actorBodyInst_s* body, const char* anim);

// actor_body/actor_body_anim/actor_body_anim_event.cpp
uint32_t actorBodyAnimEventHandler(actorBodyInst_s* body, obj::objMsg_s* msg);
void meHandle_Breath(actorBodyInst_s* body, const actorAnimEventMsg_s* event, const actorAnimEventHead_s* info);
int32_t actorBodyAnimEvent_Serialise(serialise::serialiseStream_s* stream, actorBodyAnimEvent_s* animEvent);
actorBodyBreathLocator_s* actorBodyGetBreathLocator();

// actor_body/actor_body_anim/actor_body_anim_event/actor_body_anim_event_boost.cpp
void meApplyVelocityBoostToYaw(actorBodyInst_s* body, int32_t boost, float yaw);

// actor_body/actor_body_anim/actor_body_anim_event/actor_body_anim_event_surface.cpp
void actorBodyAnimEventSurface_FootDown(actorBodyInst_s* body, const actorAnimEventMsg_s* event, const actorAnimEventFootDown_s* info);
void actorBodyAnimEventSurface_KickedUp(actorBodyInst_s* body, const actorAnimEventMsg_s* event, const actorAnimEventKickedUp_s* info);
void meGetBodyImpactCue(actorBodyInst_s* body, const char* kind);
uint32_t meGetKickedUpOpcodeAid(actorBodyInst_s* body, const ml::mlVec* position, uint32_t effect, uint8_t* aid, const char* kind);
void meDo_KickedUp(actorBodyInst_s* body, const actorAnimEventKickedUp_s* info, const ml::mlVec* position, const avatar::dbOpCodeRunTime_s* runTime, const char* kind);

// actor_body/actor_body_class.cpp
void actorBody_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* actorBodyClassFuncGet();
void actorBodyClassFuncInit(actorBodyFunc_s* funcs);

// actor_body/actor_body_draw.cpp
void _actorBodyDrawInst(actorBodyInst_s* body, uint32_t flags);

// actor_body/actor_body_flag.cpp
uint32_t actorBodyFlagGetFlagIdFromName(const char* name);
const char* actorBodyFlagGetName(uint32_t id);
int32_t actorBodyFlag_Serialise(serialise::serialiseStream_s* stream, actorBodyFlag_s* flag);

// actor_body/actor_body_floor.cpp
int32_t actorBodyFloor_Serialise(serialise::serialiseStream_s* stream, actorBodyFloor_s* floor);

// actor_body/actor_body_hit.cpp
void actorBodyHitWaterTick(actorBodyInst_s* body);
uint32_t actorBodyHitGetIgnoreSurfaceMask(actorBodyInst_s* body);
uint32_t actorBodyHitSetDeflectMode(actorBodyInst_s* body, uint32_t mode);
void actorBodyHitEnableHitResolver(actorBodyInst_s* body);
int32_t actorBodyHit_Serialise(serialise::serialiseStream_s* stream, actorBodyHit_s* hit);

// actor_body/actor_body_input.cpp
int32_t actorBodyInput_Serialise(serialise::serialiseStream_s* stream, actorBodyInput_s* input);

// actor_body/actor_body_inst.cpp
int32_t _actorBodyInstConstruct(actorBodyInst_s* body, const actorBodyParams_s* params, int32_t fromStream);
void _actorBodyInstDestruct(actorBodyInst_s* body);
float _actorBodyInstGetOccupancyRadius(actorBodyInst_s* body, ml::mlVec* position);
uint32_t _actorBodyInstResolveHitsNull(actorBodyInst_s* body);
int32_t actorBodyInst_Serialise(serialise::serialiseStream_s* stream, actorBodyInst_s* body);

// actor_body/actor_body_lookat.cpp
void actorBodyLookAtEnable(actorBodyInst_s* body, uint32_t reasons);
void actorBodyLookAtDisable(actorBodyInst_s* body, uint32_t reasons);
int32_t actorBodyLookAt_Serialise(serialise::serialiseStream_s* stream, actorBodyLookAt_s* lookAt);

// actor_body/actor_body_message.cpp
uint32_t _actorBodyMessageHandler(actorBodyInst_s* body, obj::objMsg_s* msg);

// actor_body/actor_body_move.cpp
void actorBodyMoveSetWantedVelocity(actorBodyInst_s* body, const ml::mlVec* velocity);
int32_t actorBodyMoveDeltaUnit_Serialise(serialise::serialiseStream_s* stream, actorBodyMoveDeltaUnit_s* unit);
int32_t actorBodyMoveDelta_Serialise(serialise::serialiseStream_s* stream, actorBodyMoveDelta_s* delta);
int32_t actorBodyMoveAccelerationItem_Serialise(serialise::serialiseStream_s* stream, actorBodyMoveAccelerationItem_s* item);
int32_t actorBodyMove_Serialise(serialise::serialiseStream_s* stream, actorBodyMove_s* move);

// actor_body/actor_body_postanim.cpp
void _actorBodyPostAnimUpdate(actorBodyInst_s* body);
void _actorBodyPostAnimBuild(actorBodyInst_s* body);
void meUpdateAnimatedCylinder(actorBodyInst_s* body);

// actor_body/actor_body_preanim.cpp
void _actorBodyPreAnimUpdate(actorBodyInst_s* body, pad::padInfo_s* pad);

// actor_body/actor_body_rotation.cpp
void actorBodyRotationBlend(actorBodyInst_s* body);
void actorBodyRotationClearWantedRotation(actorBodyInst_s* body);
void actorBodyRotationSetBlendDefaults(actorBodyInst_s* body);
void actorBodyRotationSetBlendValues(actorBodyInst_s* body, float first, float b, float c);
void actorBodyRotationPushBlendValues(actorBodyInst_s* body, uint32_t keep);
void actorBodyRotationSetWantedYaw(actorBodyInst_s* body, float yaw);
void actorBodyRotationSetZeroWantedRotButKeepYaw(actorBodyInst_s* body);
int32_t actorBodyRotationBlendValues_Serialise(serialise::serialiseStream_s* stream, actorBodyRotationBlendValues_s* values);
int32_t actorBodyRotation_Serialise(serialise::serialiseStream_s* stream, actorBodyRotation_s* rotation);

// actor_body/actor_body_state.cpp
uint32_t actorBodyStateSetState(actorBodyInst_s* body, uint32_t id);
uint32_t meSetStateFromPtr(actorBodyInst_s* body, actorBodyStateTableEntry_s* entry, uint32_t id);
void meCreateMoveControllerObject(actorBodyInst_s* body, const char* aid);
int32_t actorBodyState_Serialise(serialise::serialiseStream_s* stream, actorBodyState_s* state);
int32_t actorBodyStateTable_Serialise(serialise::serialiseStream_s* stream, actorBodyStateTable_s* table);
int32_t actorBodyStateTableEntry_Serialise(serialise::serialiseStream_s* stream, actorBodyStateTableEntry_s* entry);

// actor_body/actor_body_state/actor_body_state_id.cpp
uint32_t actorBodyStateIdGetIdFromName(const char* name);
const char* actorBodyStateIdGetName(uint32_t id);  // native only: the name table by id, actorBodyStateId_Null first

// actor_body/actor_body_state/actor_body_state_table.cpp
actorBodyStateTableEntry_s* actorBodyStateTableFindEntry(const actorBodyStateTable_s* table, uint32_t id);

// actor_body/actor_body_surface.cpp
int32_t actorBodySurface_Serialise(serialise::serialiseStream_s* stream, actorBodySurface_s* surface);

// actor_body/actor_body_timer.cpp
int32_t actorBodyTimer_Serialise(serialise::serialiseStream_s* stream, actorBodyTimer_s* timer);

// actor_move/actor_move_class.cpp
void actorMove_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* actorMoveClassFuncGet();
void actorMoveClassFuncInit(actorMoveFunc_s* funcs);

// actor_move/actor_move_inst.cpp
int32_t _actorMoveInstConstruct(actorMoveInst_s* move, const actorMoveParams_s* params, int32_t fromStream);
void _actorMoveInstPreAnim(actorMoveInst_s* move, pad::padInfo_s* pad);
void _actorMoveInstPostAnim(actorMoveInst_s* move);
void _actorMoveInstPostAnimNew(actorMoveInst_s* move);
int32_t actorMoveInst_Serialise(serialise::serialiseStream_s* stream, actorMoveInst_s* move);

// actor_state/actor_state_class.cpp
void actorState_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* actorStateClassFuncGet();
void actorStateClassFuncInit(actorStateFunc_s* funcs);

// actor_state/actor_state_inst.cpp
int32_t _actorStateInstConstruct(actorStateInst_s* state, const actorStateParams_s* params, int32_t fromStream);
void _actorStateInstPreAnim(actorStateInst_s* state, pad::padInfo_s* pad);
int32_t actorStateInst_Serialise(serialise::serialiseStream_s* stream, actorStateInst_s* state);

// actor_state/actor_state_netsync.cpp
void actorStateNetSyncExecuteUpdate(actorStateInst_s* state, actorStateNetSyncUpdateParams_s* params);
void actorStateNetSyncExecuteUpdateControls(avatar::avatarInst_s* actor, const actorStateNetSyncUpdateControlsParams_s* controls, actorBodyInst_s* body);

}  // namespace detip::native::actor

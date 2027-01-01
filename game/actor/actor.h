#pragma once

// actor, native: the functions of the actor itself (its class, instance, messages, tick, draw, position, exclusion
// regions, virtual pad and net sync) that have native versions, by the source file they mirror. Each is marked with
// its guest symbol where it is defined. The body, move controller and state functions are in actor_body.h, the mind's
// and strategy's in actor_mind.h.
//
// The actor classes plug into the native obj module: each ClassFuncGet fills a function table of host functions on its
// first call, and actorClassFuncGetInstall hands the six getters (actor, body, mind, strategy, state, move) to the class
// table. It has to run once before the first actor is made, as the guest's table has its getters from the start.
//
// The net sync packers, unpackers and bit size getters (actor_netsync/) are native and in the actor's net sync sets, as
// the guest's class init puts them there.

#include <cstdint>

#include "game/actor/actor_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::actor {

// The actor's body (+2416), which the vertex path code reads inline. Native only (actor_inst.cpp).
actorBodyInst_s* actorInstGetBody(const avatar::avatarInst_s* actor);

struct actorNetSyncUpdateParams_s;

// actor_class.cpp
void actorClass_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* actorClassFuncGet();
void actorClassFuncInit(actorFunc_s* funcs);
void actorClassFuncGetInstall();  // native only: the actor classes' getters handed to the class table
void actorSerialiseInstall();     // native only: the actor classes' and goals' serialisers handed to the serialise module

// actor_draw.cpp
int32_t _actorDrawInst(avatar::avatarInst_s* actor, const scene::sceneObjDrawParams_s* drawParams);
int32_t actorDraw_Serialise(serialise::serialiseStream_s* stream, actorDraw_s* draw);

// actor_inst.cpp
int32_t _actorInstConstruct(avatar::avatarInst_s* actor, const obj::objParams_s* params, int32_t fromStream);
void _actorInstDestruct(avatar::avatarInst_s* actor);
void actorInstSetBodyPtr(avatar::avatarInst_s* actor, obj::objParams_s* params);
void actorInstSetMindName(avatar::avatarInst_s* actor, const char* aid, int32_t fromStream);
void actorInstSetMindPtr(avatar::avatarInst_s* actor, obj::objParams_s* params);
void actorInstSetStrategyName(avatar::avatarInst_s* actor, const char* aid);
void actorInstSetStrategyPtr(avatar::avatarInst_s* actor, obj::objParams_s* params);
void actorInstAStarUnregister(avatar::avatarInst_s* actor);
int32_t actorInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* actor);

// actor_message.cpp
uint32_t _actorMessageHandler(avatar::avatarInst_s* actor, obj::objMsg_s* msg);
uint32_t meHandleMessage(avatar::avatarInst_s* actor, obj::objMsg_s* msg);
void meActorSceneInsert(avatar::avatarInst_s* actor, app::appScene_s* scene, int32_t again);

// actor_netsync.cpp
void _actorNetSyncTick(avatar::avatarInst_s* actor);

// actor_netsync/actor_netsync_create.cpp
void _actorNetSyncCreateExecute(avatar::avatarInst_s* actor, const actorNetSyncCreateParams_s* params);

// actor_netsync/actor_netsync_docreate.cpp
void _actorNetSyncDOV1CreateExecute(avatar::avatarInst_s* actor, const actorNetSyncDOV1CreateParams_s* params);
uint32_t _avatarNetSyncCreateGetParamsSize();

// actor_netsync/actor_netsync_dov2create.cpp
void _actorNetSyncDOV2CreateExecute(avatar::avatarInst_s* actor, const actorNetSyncDOV2CreateParams_s* params);

// actor_netsync/actor_netsync_poscheck.cpp
void actorNetSyncPosCheckTick(avatar::avatarInst_s* actor);

// actor_netsync/actor_netsync_update.cpp
uint32_t _actorNetSyncUpdateGetUpdateParamsSize();
void _actorNetSyncUpdateExecute(avatar::avatarInst_s* actor, const actorNetSyncUpdateParams_s* params);

// actor_pos.cpp
void actorPosSet(avatar::avatarInst_s* actor, const ml::mlVec* pos);

// actor_region.cpp
void actorRegionTick(avatar::avatarInst_s* actor);
int32_t actorRegion_Serialise(serialise::serialiseStream_s* stream, actorRegion_s* region);

// actor_tick.cpp
void _actorTickInst(avatar::avatarInst_s* actor);

// actor_vpad.cpp
void actorVPadTick(avatar::avatarInst_s* actor);
void actorVPadSetPad(avatar::avatarInst_s* actor, uint32_t kind);

}  // namespace detip::native::actor

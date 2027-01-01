#pragma once

// entity pinata walk state, native (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk.cpp):
// a pinata walks or runs where its pad steers it.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataWalk_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataWalkClassFuncGet();
int32_t entityStatePinataWalk_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataWalk_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataWalk_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataWalk_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataWalk_meProcessTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);
void entityStatePinataWalk_meUpdateState(entityStatePinataWalkInst_s* state, pad::padInfo_s* pad);
void entityStatePinataWalk_meUpdateCurrentAnimation(entityStatePinataWalkInst_s* state, actor::actorBodyInst_s* body, float speed);
void entityStatePinataWalk_meCarrotOnAStickTest(entityStatePinataWalkInst_s* state, avatar::avatarInst_s* actor);
void entityStatePinataWalk_meUpdateAnimation(entityStatePinataWalkInst_s* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body);
void entityStatePinataWalk_meSetMode(entityStatePinataWalkInst_s* state, actor::actorBodyInst_s* body, int32_t mode);
uint32_t entityStatePinataWalk_meGetStateFromTransition(entityStatePinataWalkInst_s* state, uint32_t transition);
int32_t entityStatePinataWalkInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataWalkInst_s* state);

// Native only: the walk state's instance serialiser handed to the serialise module under its class node type (10000
// and the class id).
void entityStatePinataWalkSerialiseInstall();

}  // namespace detip::native::entity

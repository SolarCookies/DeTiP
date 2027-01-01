#pragma once

// entity pinata turn state, native (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_turn.cpp):
// a pinata turns on the spot to face where it wants to go.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_turn_types.h"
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

// Native only: the turn's own sizes (its table points at a getter the linker shares with bifPartPerchPath,
// sub_822BB1B8: 176 and 208 bytes on the guest).
void entityStatePinataTurn_meGetSize(obj::objSizeInfo_s* sizeInfo);

obj::objFunc_s* entityStatePinataTurnClassFuncGet();
int32_t entityStatePinataTurn_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataTurn_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataTurn_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataTurn_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataTurn_meProcessTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);
void entityStatePinataTurn_meUpdateState(entityStatePinataTurnInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataTurn_meGetStateFromTransition(entityStatePinataTurnInst_s* state, uint32_t transition);
void entityStatePinataTurn_meSetAnimationSpeed(entityStatePinataTurnInst_s* state, uint32_t useStats);
void entityStatePinataTurn_meSetLookAt(entityStatePinataTurnInst_s* state, avatar::avatarInst_s* actor);
void entityStatePinataTurn_meUpdateAnimation(entityStatePinataTurnInst_s* state);
void entityStatePinataTurn_meSetMode(entityStatePinataTurnInst_s* state, int32_t mode);
void entityStatePinataTurn_meGenerateTurn(entityStatePinataTurnInst_s* state, pad::padInfo_s* pad);
int32_t entityStatePinataTurnInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTurnInst_s* state);

// Native only: the turn state's instance serialiser handed to the serialise module under its class node type (10000
// and the class id).
void entityStatePinataTurnSerialiseInstall();

}  // namespace detip::native::entity

#pragma once

// entity pinata tiptoe state, native (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_tiptoe.cpp):
// a pinata sneaks along slowly, with its own turning and anims.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_tiptoe_types.h"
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

void entityStatePinataTiptoe_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataTiptoeClassFuncGet();
int32_t entityStatePinataTiptoe_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataTiptoe_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataTiptoe_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataTiptoe_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataTiptoe_meProcessTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);
void entityStatePinataTiptoe_meSetSubState(entityStatePinataTiptoeInst_s* state, actor::actorBodyInst_s* body, int32_t subState);
void entityStatePinataTiptoe_meGeneratedWantedVelocity(entityStatePinataTiptoeInst_s* state, actor::actorBodyInst_s* body, pad::padInfo_s* pad);
void entityStatePinataTiptoe_meUpdateAnimation(entityStatePinataTiptoeInst_s* state, actor::actorBodyInst_s* body, avatar::avatarInst_s* actor);
int32_t entityStatePinataTiptoeInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTiptoeInst_s* state);

// Native only: the tiptoe state's instance serialiser handed to the serialise module under its class node type (10000
// and the class id).
void entityStatePinataTiptoeSerialiseInstall();

}  // namespace detip::native::entity

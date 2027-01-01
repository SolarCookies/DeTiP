#pragma once

// entity pinata strafe state, native (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_strafe.cpp):
// a pinata steps sideways, forwards or back while it keeps facing the same way.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_strafe_types.h"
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

// Native only: the strafe's own sizes (its table points at a getter the linker shares with
// entitySceneControlPinataLive, sub_823E7A28: 160 and 208 bytes on the guest).
void entityStatePinataStrafe_meGetSize(obj::objSizeInfo_s* sizeInfo);

obj::objFunc_s* entityStatePinataStrafeClassFuncGet();
int32_t entityStatePinataStrafe_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataStrafe_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataStrafe_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataStrafe_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataStrafe_meProcessTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);
void entityStatePinataStrafe_meUpdateAnimation(entityStatePinataStrafeInst_s* state, pad::padInfo_s* pad);
void entityStatePinataStrafe_meSetMode(entityStatePinataStrafeInst_s* state, int32_t mode);
uint32_t entityStatePinataStrafe_meGetStateFromTransition(entityStatePinataStrafeInst_s* state, uint32_t transition);
void entityStatePinataStrafe_meGenerateStrafe(entityStatePinataStrafeInst_s* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, pad::padInfo_s* pad);
int32_t entityStatePinataStrafeInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataStrafeInst_s* state);

// Native only: the strafe state's instance serialiser handed to the serialise module under its class node type (10000
// and the class id).
void entityStatePinataStrafeSerialiseInstall();

}  // namespace detip::native::entity

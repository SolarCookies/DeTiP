#pragma once

// entity state pinata sick, native: the sick state (class 92): a sick pinata twitches, shows its sick effect and offers
// the doctor (stage 1 entity_state_pinata_sick.cpp).

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_sick_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataSick_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataSickClassFuncGet();
void entityStatePinataSick_meInitNextTwitch(entityStatePinataSickInst_s* state);
int32_t entityStatePinataSick_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataSick_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataSick_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataSick_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataSick_meUpdateAnimation(entityStatePinataSickInst_s* state, entityBodyPinataInst_s* body);
void entityStatePinataSick_meSetAButton(avatar::avatarInst_s* actor, uint32_t enable);
int32_t entityStatePinataSickInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSickInst_s* state);

}  // namespace detip::native::entity

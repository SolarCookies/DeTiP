#pragma once

// entity state pinata sleep, native: the sleep state (class 93): a pinata sleeps (paddling in water), twitches and
// shows its zeds (stage 1 entity_state_pinata_sleep.cpp).

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_sleep_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataSleep_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataSleepClassFuncGet();
void entityStatePinataSleep_meInitNextTwitch(entityStatePinataSleepInst_s* state);
int32_t entityStatePinataSleep_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataSleep_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataSleep_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataSleep_meProcessTransitionMsg(entityStatePinataSleepInst_s* state, entityMsgStateTransition_s* msg);
uint32_t entityStatePinataSleep_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataSleep_meUpdateAnimation(entityStatePinataSleepInst_s* state, entityBodyPinataInst_s* body);
int32_t entityStatePinataSleepInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSleepInst_s* state);

}  // namespace detip::native::entity

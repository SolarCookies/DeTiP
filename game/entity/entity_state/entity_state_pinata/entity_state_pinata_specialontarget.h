#pragma once

// entity state pinata special on target, native: the special on target state (class 102), in which a pinata uses its
// special ability on a target (stage 1 entity_state_pinata_specialontarget.cpp).

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_specialontarget/entity_state_pinata_specialontarget_netsync.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_specialontarget_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataSpecialOnTarget_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataSpecialOnTargetClassFuncGet();
int32_t entityStatePinataSpecialOnTarget_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataSpecialOnTarget_meInstDestruct(obj::objInst_s* inst);
void meEntityStatePinataSpecialOnTargetUpdateTarget(entityStatePinataSpecialOnTargetInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body);
void entityStatePinataSpecialOnTarget_meUpdateRemoteTarget(entityStatePinataSpecialOnTargetInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body);
void entityStatePinataSpecialOnTarget_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataSpecialOnTarget_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
int32_t entityStatePinataSpecialOnTargetInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSpecialOnTargetInst_s* state);

}  // namespace detip::native::entity

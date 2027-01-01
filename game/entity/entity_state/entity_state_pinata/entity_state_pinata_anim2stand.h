#pragma once

// entity state pinata anim2stand, native: the functions of the anim to stand state (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.cpp and its net sync file), which its
// children call. Its size and message handler are in the knock back and time bomb files, as in stage 1.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand/entity_state_pinata_anim2stand_netsync.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_state_pinata_anim2stand.cpp
obj::objFunc_s* entityStatePinataAnim2StandClassFuncGet();
void entityStatePinataAnim2Stand_meSetMode(entityStatePinataAnim2StandInst_s* state, int32_t mode);
void entityStatePinataAnim2StandClassFuncInit(actor::actorStateFunc_s* funcs);
int32_t entityStatePinataAnim2Stand_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataAnim2Stand_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataAnim2StandInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
void entityStatePinataAnim2Stand_meUpdateAnimation(entityStatePinataAnim2StandInst_s* state, entityBodyPinataInst_s* body);
void entityStatePinataAnim2Stand_meUpdateState(entityStatePinataAnim2StandInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataAnim2Stand_meProcessTransitionMsg(entityStatePinataAnim2StandInst_s* state, entityMsgStateTransition_s* msg);
uint32_t entityStatePinataAnim2Stand_meGetStateFromTransition(entityStatePinataAnim2StandInst_s* state, entityBodyPinataInst_s* body, uint32_t transition);
uint32_t entityStatePinataAnim2Stand_meAnimIsAtEnd(avatar::avatarInst_s* avatar);
int32_t entityStatePinataAnim2StandInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataAnim2StandInst_s* state);

// The anim to stand state's size and message handler sit with the knock back and time bomb states' functions, as the
// guest's do (entity_state_pinata_knockback.h, entity_state_pinata_timebomb.h).
void entityStatePinataAnim2Stand_meGetSize(obj::objSizeInfo_s* sizeInfo);
uint32_t entityStatePinataAnim2Stand_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);

}  // namespace detip::native::entity

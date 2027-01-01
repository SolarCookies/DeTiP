#pragma once

// entity state pinata perch, native: the perch state's functions (entity_state_pinata_perch.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

struct entityBodyPinataInst_s;

void entityStatePinataPerch_meGetSize(obj::objSizeInfo_s* sizeInfo);  // native only (the guest's table shares bifPartPerchPath_meGetSize)
obj::objFunc_s* entityStatePinataPerchClassFuncGet();
void entityStatePinataPerch_meSetMode(entityStatePinataPerchInst_s* state, actor::actorBodyInst_s* body, uint32_t mode);
void entityStatePinataPerch_meInstDestruct(entityStatePinataPerchInst_s* state);
void entityStatePinataPerch_meInstPreAnim(entityStatePinataPerchInst_s* state, pad::padInfo_s* pad);
void entityStatePinataPerch_meInstMessage(entityStatePinataPerchInst_s* state, obj::objMsg_s* msg);
uint32_t entityStatePinataPerchCheckPerch(entityBodyPinataInst_s* body);
void entityStatePinataPerch_meUpdateState(entityStatePinataPerchInst_s* state, actor::actorBodyInst_s* body, pad::padInfo_s* pad);
void entityStatePinataPerch_meUpdateAnimation(entityStatePinataPerchInst_s* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body);
int32_t entityStatePinataPerch_meInstConstruct(entityStatePinataPerchInst_s* state, const entityStatePinataPerchParams_s* params, int32_t fromStream);
void entityStatePinataPerch_meProcessTransitionMsg(entityStatePinataPerchInst_s* state, entityMsgStateTransition_s* msg);
uint32_t entityStatePinataPerch_meGetStateFromTransition(entityStatePinataPerchInst_s* state, uint32_t transition);
uint32_t meEntityStatePinataPerchNetSyncGetUpdateSize(const obj::objInst_s* inst);
void meEntityStatePinataPerchNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void meEntityStatePinataPerchNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);
entityStatePinataPerchInst_s* meEntityStatePinataPerchNetSyncExecuteUpdate(entityStatePinataPerchInst_s* state, const entityStatePinataPerchNetSyncUpdateParams_s* params);
int32_t entityStatePinataPerchInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPerchInst_s* state);

}  // namespace detip::native::entity

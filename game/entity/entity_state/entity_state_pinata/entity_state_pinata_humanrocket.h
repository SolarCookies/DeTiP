#pragma once

// entity state pinata human rocket, native: the human rocket state's functions (entity_state_pinata_humanrocket.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_humanrocket_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataHumanRocket_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataHumanRocketClassFuncGet();
int32_t entityStatePinataHumanRocket_meInstConstruct(entityStatePinataHumanRocketInst_s* state, const entityStatePinataHumanRocketParams_s* params, int32_t fromStream);
void entityStatePinataHumanRocket_meInstDestruct(entityStatePinataHumanRocketInst_s* state);
void entityStatePinataHumanRocket_meInstPreAnim(entityStatePinataHumanRocketInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataHumanRocket_meTickState(entityStatePinataHumanRocketInst_s* state);
uint32_t entityStatePinataHumanRocket_meTickFlying(entityStatePinataHumanRocketInst_s* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body);
void entityStatePinataHumanRocket_meSetMode(entityStatePinataHumanRocketInst_s* state, uint32_t mode);
uint32_t entityStatePinataHumanRocket_meInstMessage(entityStatePinataHumanRocketInst_s* state, obj::objMsg_s* msg);
int32_t entityStatePinataHumanRocketInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHumanRocketInst_s* state);

}  // namespace detip::native::entity

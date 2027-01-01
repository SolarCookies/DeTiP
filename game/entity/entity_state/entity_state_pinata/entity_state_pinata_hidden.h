#pragma once

// entity state pinata hidden, native: the hidden state's functions (entity_state_pinata_hidden.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_hidden_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataHidden_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataHiddenClassFuncGet();
int32_t entityStatePinataHidden_meInstConstruct(entityStatePinataHiddenInst_s* state, const entityStatePinataHiddenParams_s* params, int32_t fromStream);
void entityStatePinataHidden_meInstDestruct(entityStatePinataHiddenInst_s* state);
void entityStatePinataHidden_meInstPreAnim(entityStatePinataHiddenInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataHidden_meInstMessage(entityStatePinataHiddenInst_s* state, obj::objMsg_s* msg);
void entityStatePinataHidden_meSetMode(entityStatePinataHiddenInst_s* state, actor::actorBodyInst_s* body, uint32_t mode);
void meEntityStatePinataHiddenUpdateState(entityStatePinataHiddenInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataHidden_meGetStateFromTransition(entityStatePinataHiddenInst_s* state, uint32_t transition);
int32_t entityStatePinataHiddenInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHiddenInst_s* state);

}  // namespace detip::native::entity

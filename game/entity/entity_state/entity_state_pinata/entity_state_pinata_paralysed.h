#pragma once

// entity state pinata paralysed, native: the paralysed state's functions (entity_state_pinata_paralysed.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_paralysed_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

obj::objFunc_s* entityStatePinataParalysedClassFuncGet();
int32_t entityStatePinataParalysed_meInstConstruct(entityStatePinataParalysedInst_s* state, const entityStatePinataParalysedParams_s* params, int32_t fromStream);
void entityStatePinataParalysed_meInstDestruct(entityStatePinataParalysedInst_s* state);
void entityStatePinataParalysed_meInstPreAnim(entityStatePinataParalysedInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataParalysed_meInstMessage(entityStatePinataParalysedInst_s* state, obj::objMsg_s* msg);
void entityStatePinataParalysed_meSetMode(entityStatePinataParalysedInst_s* state, actor::actorBodyInst_s* body, uint32_t mode);
void entityStatePinataParalysed_meUpdateParalysedEffect(entityStatePinataParalysedInst_s* state);
int32_t entityStatePinataParalysedInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataParalysedInst_s* state);
int32_t entityStatePinataParalysedOwnParams_Serialise(serialise::serialiseStream_s* stream, entityStatePinataParalysedOwnParams_s* ownParams);

}  // namespace detip::native::entity

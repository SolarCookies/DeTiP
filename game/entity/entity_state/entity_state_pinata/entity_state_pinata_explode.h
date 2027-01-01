#pragma once

// entity state pinata explode, native: the explode state's functions (stage 1 entity_state_pinata_explode.cpp), each
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_explode_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataExplode_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataExplodeClassFuncGet();
int32_t entityStatePinataExplode_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataExplode_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataExplode_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
void entityStatePinataExplode_meInstPostAnim(actor::actorStateInst_s* state);
uint32_t entityStatePinataExplode_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataExplode_meStartEffect(entityStatePinataExplodeInst_s* state);
int32_t entityStatePinataExplodeInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataExplodeInst_s* state);
void entityStatePinataExplodeSerialiseInstall();  // native only

}  // namespace detip::native::entity

#pragma once

// entity state pinata fly into, native: the fly into state's functions (stage 1 entity_state_pinata_flyinto.cpp), each
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_flyinto_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataFlyInto_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataFlyIntoClassFuncGet();
int32_t entityStatePinataFlyInto_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataFlyInto_meInstDestruct(obj::objInst_s* inst);
uint32_t entityStatePinataFlyInto_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataFlyInto_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
void entityStatePinataFlyInto_meSetMode(entityStatePinataFlyIntoInst_s* state, uint32_t mode);
int32_t entityStatePinataFlyIntoInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFlyIntoInst_s* state);
void entityStatePinataFlyIntoSerialiseInstall();  // native only

}  // namespace detip::native::entity

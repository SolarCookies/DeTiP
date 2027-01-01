#pragma once

// entity state pinata produce ready, native: the produce ready state (class 107), an animal ready to give its produce
// (stage 1 entity_state_pinata_produceready.cpp).

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_produceready_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataProduceReady_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataProduceReadyClassFuncGet();
int32_t entityStatePinataProduceReady_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataProduceReady_meInstDestruct(obj::objInst_s* inst);
uint32_t entityStatePinataProduceReady_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
int32_t entityStatePinataProduceReadyInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataProduceReadyInst_s* state);

}  // namespace detip::native::entity

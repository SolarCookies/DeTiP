#pragma once

// entity state pinata give drugs, native: the give drugs state's functions (entity_state_pinata_givedrugs.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_givedrugs_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataGiveDrugs_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataGiveDrugsClassFuncGet();
void entityStatePinataGiveDrugs_meSetMode(entityStatePinataGiveDrugsInst_s* state, uint32_t mode);
int32_t entityStatePinataGiveDrugs_meInstConstruct(entityStatePinataGiveDrugsInst_s* state, const entityStatePinataGiveDrugsParams_s* params, int32_t fromStream);
void entityStatePinataGiveDrugs_meInstPreAnim(entityStatePinataGiveDrugsInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataGiveDrugs_meInstMessage(entityStatePinataGiveDrugsInst_s* state, obj::objMsg_s* msg);
void entityStatePinataGiveDrugs_meUpdateAnimation(entityStatePinataGiveDrugsInst_s* state);
int32_t entityStatePinataGiveDrugsInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataGiveDrugsInst_s* state);

}  // namespace detip::native::entity

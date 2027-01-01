#pragma once

// entity state pinata groom, native: the groom state (class 101), an anim to stand state that holds the pinata's own
// looking about (stage 1 entity_state_pinata_groom.cpp).

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_groom_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::entity {

void entityStatePinataGroom_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataGroomClassFuncGet();
int32_t entityStatePinataGroom_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataGroom_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataGroom_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);

}  // namespace detip::native::entity

#pragma once

// entity state pinata rest, native: the rest state (class 91), an anim to stand state with the paddling rest anims
// under water (stage 1 entity_state_pinata_rest.cpp). Its pre anim step is the time bomb state's as well.

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::entity {

obj::objFunc_s* entityStatePinataRestClassFuncGet();
int32_t entityStatePinataRest_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataRest_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataRest_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);

}  // namespace detip::native::entity

#pragma once

// entity state pinata dizzy, native: the dizzy state (class 99), an anim to stand state that loops for as long as the
// pinata stays dizzy and ends a fight when a projectile hits it (stage 1 entity_state_pinata_dizzy.cpp).

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

obj::objFunc_s* entityStatePinataDizzyClassFuncGet();
int32_t entityStatePinataDizzy_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
uint32_t entityStatePinataDizzy_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);

}  // namespace detip::native::entity

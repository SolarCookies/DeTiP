#pragma once

// entity state pinata time bomb, native: the time bomb state (class 108), an anim to stand state whose body pulses its
// colour while it runs (stage 1 entity_state_pinata_timebomb.cpp). The anim to stand state's message handler sits in
// its file.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

obj::objFunc_s* entityStatePinataTimeBombClassFuncGet();
int32_t entityStatePinataTimeBomb_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataTimeBomb_meInstDestruct(obj::objInst_s* inst);

}  // namespace detip::native::entity

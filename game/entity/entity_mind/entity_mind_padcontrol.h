#pragma once

// entity mind padcontrol, native: the pad control mind (class 73), a basic pinata mind driven by a player's pad: its
// class table and construction (stage 1 game/entity/entity_mind/entity_mind_padcontrol.cpp).

#include <cstdint>

#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"

namespace detip::native::entity {

void entityMindPadControl_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityMindPadControlClassFuncGet();
int32_t entityMindPadControl_meInstConstruct(actor::actorMindInst_s* mind, const actor::actorMindParams_s* params, int32_t fromStream);
void entityMindPadControl_meInstDestruct(actor::actorMindInst_s* mind);

}  // namespace detip::native::entity

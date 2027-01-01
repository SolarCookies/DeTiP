#pragma once

// entity mind pinata basic class, native: the basic pinata mind class (class 71, the base of the animal and pad
// control minds): its function table and message handler (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_basic/entity_mind_pinata_basic_class.cpp).

#include <cstdint>

#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"

namespace detip::native::entity {

obj::objFunc_s* entityMindPinataBasicClassFuncGet();
void entityMindPinataBasicClassFuncInit(actor::actorMindFunc_s* funcs);
uint32_t entityMindPinataBasic_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);

}  // namespace detip::native::entity

#pragma once

// entity mind pinata basic initialisegoal, native: the basic pinata mind's goal set up (stage 1
// game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_initialisegoal.cpp).

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"

namespace detip::native::entity {

uint32_t _entityMindPinataBasicInitialiseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

}  // namespace detip::native::entity

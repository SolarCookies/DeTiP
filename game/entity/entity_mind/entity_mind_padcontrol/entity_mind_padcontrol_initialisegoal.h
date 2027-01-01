#pragma once

// entity mind padcontrol initialisegoal, native: the pad control mind's goal initialisation (stage 1
// game/entity/entity_mind/entity_mind_padcontrol/entity_mind_padcontrol_initialisegoal.cpp).

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"

namespace detip::native::entity {

uint32_t _entityMindPadControlInitialiseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

}  // namespace detip::native::entity

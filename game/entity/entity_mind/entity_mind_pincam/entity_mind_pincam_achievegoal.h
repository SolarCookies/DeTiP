#pragma once

// entity mind pincam achievegoal, native: the pincam mind's goals, each run by its camera goal (stage 1
// game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_achievegoal.cpp). Marked with its guest symbol where it is
// defined.

#include <cstdint>

#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"

namespace detip::native::entity {

uint32_t _entityMindPincamAchieveGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

}  // namespace detip::native::entity

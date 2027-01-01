#pragma once

// entity mind pincam releasegoal, native: the end of a pincam goal (stage 1
// game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_releasegoal.cpp). Marked with its guest symbol where it is
// defined.

#include <cstdint>

#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"

namespace detip::native::entity {

void _entityMindPincamReleaseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

}  // namespace detip::native::entity

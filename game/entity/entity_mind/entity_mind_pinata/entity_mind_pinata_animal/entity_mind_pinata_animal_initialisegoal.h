#pragma once

// entity mind pinata animal initialisegoal, native: the animal mind's start of a goal (its table's initialiseGoal).

#include <cstdint>

#include "game/actor/actor_types.h"

namespace detip::native::entity {

uint32_t _entityMindPinataAnimalInitialiseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

}  // namespace detip::native::entity

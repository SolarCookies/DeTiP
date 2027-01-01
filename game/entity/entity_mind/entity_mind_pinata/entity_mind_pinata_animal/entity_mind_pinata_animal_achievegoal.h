#pragma once

// entity mind pinata animal achieve goal, native: the animal mind's achieve goal step (its class table's achieveGoal
// slot), which runs the goals of entity_mind_pinata_animal_achievegoal and hands any other goal to the basic pinata
// mind.

#include <cstdint>

#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"

namespace detip::native::entity {

uint32_t _entityMindPinataAnimalAchieveGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

}  // namespace detip::native::entity

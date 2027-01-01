#pragma once

// entity_mind_pinata_animal_achievegoal_walktodestsurfaceaware, native: the animal mind's surface aware walk to
// destination goal: gates, surfaces and a route planned as if no other actor were there (stage 1
// game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal).

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::entity {

uint32_t entityMindPinataAnimalAchieveGoal_WalkToDestSurfaceAware(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_WalkToDestinationSurfaceAware_s* goal);

}  // namespace detip::native::entity

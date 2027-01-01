#pragma once

// entity_mind_pinata_animal_achievegoal_landattarget, native: the animal mind's land at target goal: flying to a flight
// target and checking the way down is clear (stage 1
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

int32_t entityMindPinataAnimalAchieveGoal_LandAtTarget(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_LandAtTarget_Extra_s* extra, actor::actorMindGoal_LandAtTarget_Runtime_s* runtime);

}  // namespace detip::native::entity

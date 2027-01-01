#pragma once

// entity_mind_pinata_animal_achievegoal_reformatposition, native: the animal mind's reform at position goal: walking
// back to a point, or being warped there (stage 1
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

uint32_t entityMindPinataAnimalAchieveGoal_ReformAtPosition(avatar::avatarInst_s* actor, pad::padInfo_s* vpad, actor::actorMindGoal_ReformAtPosition_Runtime_s* runtime, const ml::mlVec* target);

}  // namespace detip::native::entity

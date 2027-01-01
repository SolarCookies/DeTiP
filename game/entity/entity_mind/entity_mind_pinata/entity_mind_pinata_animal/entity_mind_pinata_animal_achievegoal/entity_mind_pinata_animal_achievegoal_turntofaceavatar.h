#pragma once

// entity_mind_pinata_animal_achievegoal_turntofaceavatar, native: the animal mind's goal that turns it to face its
// target avatar (stage 1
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

uint32_t entityMindPinataAnimalAchieveGoal_TurnToFaceAvatar(entityMindPinataAnimalInst_s* mind, entityBodyPinataInst_s* body, pad::padInfo_s* vpad, actor::actorMindGoal_TurnToFaceAvatar_s* goal);

}  // namespace detip::native::entity

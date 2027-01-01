#pragma once

// entity mind pinata basic achievegoal climb, native: the climb around goal of a basic pinata mind (stage 1
// game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/
// entity_mind_pinata_basic_achievegoal_climb.cpp).

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

uint32_t entityMindPinataBasicAchieveGoal_ClimbAround(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);
void entityMindPinataBasic_meSetTurnStick(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, const entityBodyPinataPathMovement_s* movement);

}  // namespace detip::native::entity

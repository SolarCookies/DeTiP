#pragma once

// entity mind pinata basic achievegoal takeoff, native: the take off goal of a basic pinata mind (stage 1
// game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/
// entity_mind_pinata_basic_achievegoal_takeoff.cpp).

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"

namespace detip::native::entity {

uint32_t entityMindPinataBasicInitialiseGoal_TakeOff(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);
uint32_t entityMindPinataBasicAchieveGoal_TakeOff(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

}  // namespace detip::native::entity

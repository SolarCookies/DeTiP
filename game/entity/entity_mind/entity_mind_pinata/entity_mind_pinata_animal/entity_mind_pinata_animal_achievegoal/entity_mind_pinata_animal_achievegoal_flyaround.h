#pragma once

// entity mind pinata animal achieve goal fly around, native: the animal mind's fly around goal (stage 1
// game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/
// entity_mind_pinata_animal_achievegoal_flyaround.cpp): its runtime checks, steering, height and collision tests, and
// the actor mind tick the pad control and pincam minds use as their own.

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/entity/entity_mind_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::entity {

void entityMindActorMindTick(actor::actorMindInst_s* mind, pad::padInfo_s* pad);
uint32_t entityMindPinataAnimalAchieveGoal_FlyAroundRuntime(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_FlyAround_Runtime_s* runtime);
void entityMindPinataAnimalFlyAround_meTick(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_FlyAround_Runtime_s* runtime);

}  // namespace detip::native::entity

// entity_strategy_pinata_animal_id_hatchedcheer, native: the HatchedCheer strategy: a newly hatched animal cheers.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"

namespace detip::native::entity {

using namespace id05;

// entityStrategyPinataAnimalIdHatchedCheerInit(strategy): three cheers, the animal standing up between them.
void entityStrategyPinataAnimalIdHatchedCheerInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  AddTransitionGoal(mind, kTransitionCheer);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  AddTransitionGoal(mind, kTransitionCheer);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  AddTransitionGoal(mind, kTransitionCheer);
}
DETIP_NATIVE(sub_824693F0, entityStrategyPinataAnimalIdHatchedCheerInit);

// entityStrategyPinataAnimalIdHatchedCheerTick(strategy): once the cheer is done the animal does something else.
void entityStrategyPinataAnimalIdHatchedCheerTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (GoalListEmpty(Mind(strategy))) {
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_824694D0, entityStrategyPinataAnimalIdHatchedCheerTick);

}  // namespace detip::native::entity

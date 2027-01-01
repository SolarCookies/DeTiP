// entity_strategy_pinata_animal_id_null, native: the Null strategy: the animal does nothing.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;

// entityStrategyPinataAnimalIdNullInit(strategy): the animal's goals cleared.
void entityStrategyPinataAnimalIdNullInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindGoalListClear(ActorMind(Actor(strategy)));
}
DETIP_NATIVE(sub_82473680, entityStrategyPinataAnimalIdNullInit);

}  // namespace detip::native::entity

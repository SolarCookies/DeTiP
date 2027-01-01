// entity_strategy_pinata_animal_id_conjurealert, native: the ConjureAlert strategy: a helper clicks its fingers to
// raise an alert.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"

namespace detip::native::entity {

using namespace strategy;

// entityStrategyPinataAnimalIdConjureAlertInit(strategy): the finger click transition is added to the goals.
void entityStrategyPinataAnimalIdConjureAlertInit(entityStrategyPinataAnimalInst_s* strategy) {
  AddTransitionGoal(ActorMind(Actor(strategy)), kTransitionClickFingers);
}
DETIP_NATIVE(sub_82445E60, entityStrategyPinataAnimalIdConjureAlertInit);

}  // namespace detip::native::entity

// entity_strategy_pinata_animal_id_pestattackhelper, native: the pest strategy that attacks a helper, as retail keeps
// it: it is never chosen, and once its goals are done the animal picks something else to do.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStateAttack = 34;

}  // namespace

// entityStrategyPinataAnimalIdPestAttackHelperCanDo(strategy): always 0 (the garden region is asked for and ignored).
float entityStrategyPinataAnimalIdPestAttackHelperCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataAvatarGetGardenRegionAtPosition(Actor(strategy));
  return 0.0f;
}
DETIP_NATIVE(sub_82475588, entityStrategyPinataAnimalIdPestAttackHelperCanDo);

// entityStrategyPinataAnimalIdPestAttackHelperTick(strategy): once the attack's goals are done, pick something else.
void entityStrategyPinataAnimalIdPestAttackHelperTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != kStateAttack) {
    return;
  }
  if (!GoalListEmpty(Mind(strategy))) {
    return;
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_824755B8, entityStrategyPinataAnimalIdPestAttackHelperTick);

}  // namespace detip::native::entity

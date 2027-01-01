// entity_strategy_pinata_animal_id_waitforinterrupt, native: an animal stands and waits until something interrupts it.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyWaitForInterrupt = 1232;

}  // namespace

// entityStrategyPinataAnimalIdWaitForInterruptCanDo(strategy): 1 when this strategy was requested (the selector's
// priority strategy), else 0.
float entityStrategyPinataAnimalIdWaitForInterruptCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_selector.priorityNextStrategy == kStrategyWaitForInterrupt ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824A1D18, entityStrategyPinataAnimalIdWaitForInterruptCanDo);

// entityStrategyPinataAnimalIdWaitForInterruptInit(strategy): the stand transition.
void entityStrategyPinataAnimalIdWaitForInterruptInit(entityStrategyPinataAnimalInst_s* strategy) {
  AddTransitionGoal(Mind(strategy), kTransitionStand);
}
DETIP_NATIVE(sub_824A1D40, entityStrategyPinataAnimalIdWaitForInterruptInit);

}  // namespace detip::native::entity

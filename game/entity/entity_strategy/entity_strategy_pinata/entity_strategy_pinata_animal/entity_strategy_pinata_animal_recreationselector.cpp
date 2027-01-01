// entity_strategy_pinata_animal_recreationselector, native: the selector of the recreation strategies.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_selector_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStrategyCount = 10;

}  // namespace

// entityStrategyPinataAnimalRecreationSelectorConstruct(strategy, scene): the selector of the recreation strategies, weighted for the
// actor's tag, built on its static table (the entries at 0x82BD18B8, the static runtime record at 0x83DBE268).
void entityStrategyPinataAnimalRecreationSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene) {
  ConstructSubSelector(strategy, scene, kStrategyCount, kWeightsRecreation, kStrategyTableRecreation, &strategy->_recreation._selector, strategy->_recreation.runtimeTable);
}
DETIP_NATIVE(sub_824AFCF8, entityStrategyPinataAnimalRecreationSelectorConstruct);

}  // namespace detip::native::entity

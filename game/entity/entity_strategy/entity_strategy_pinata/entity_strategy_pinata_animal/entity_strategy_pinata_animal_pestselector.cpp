// entity_strategy_pinata_animal_pestselector, native: the selector of the pest behaviours.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_selector_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStrategyCount = 7;

}  // namespace

// entityStrategyPinataAnimalPestSelectorConstruct(strategy, scene): the selector of the pest behaviours, weighted for the
// actor's tag, built on its static table (the entries at 0x82BD3088, the static runtime record at 0x83DBE25C).
void entityStrategyPinataAnimalPestSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene) {
  ConstructSubSelector(strategy, scene, kStrategyCount, kWeightsPest, kStrategyTablePest, &strategy->_pestSelectBehaviour._selector, strategy->_pestSelectBehaviour.runtimeTable);
}
DETIP_NATIVE(sub_824AF950, entityStrategyPinataAnimalPestSelectorConstruct);

}  // namespace detip::native::entity

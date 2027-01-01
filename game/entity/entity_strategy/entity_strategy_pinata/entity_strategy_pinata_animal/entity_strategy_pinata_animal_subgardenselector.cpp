// entity_strategy_pinata_animal_subgardenselector, native: the selector of the sub garden behaviours.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_selector_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStrategyCount = 2;

}  // namespace

// entityStrategyPinataAnimalSubGardenSelectorConstruct(strategy, scene): the selector of the sub garden behaviours, weighted for the
// actor's tag, built on its static table (the entries at 0x82BC0EF0, the static runtime record at 0x83DBE270).
void entityStrategyPinataAnimalSubGardenSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene) {
  ConstructSubSelector(strategy, scene, kStrategyCount, kWeightsSubGarden, kStrategyTableSubGarden, &strategy->_subGardenSelectBehaviour._selector, strategy->_subGardenSelectBehaviour.runtimeTable);
}
DETIP_NATIVE(sub_824B2968, entityStrategyPinataAnimalSubGardenSelectorConstruct);

}  // namespace detip::native::entity

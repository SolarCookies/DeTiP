// entity_strategy_pinata_animal_playselector, native: the selector of the play strategies.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_selector_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStrategyCount = 3;

}  // namespace

// entityStrategyPinataAnimalPlaySelectorConstruct(strategy, scene): the selector of the play strategies, weighted for the
// actor's tag, built on its static table (the entries at 0x82BD2C30, the static runtime record at 0x83DBE260).
void entityStrategyPinataAnimalPlaySelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene) {
  ConstructSubSelector(strategy, scene, kStrategyCount, kWeightsPlay, kStrategyTablePlay, &strategy->_play._selector, strategy->_play.runtimeTable);
}
DETIP_NATIVE(sub_824AF9C8, entityStrategyPinataAnimalPlaySelectorConstruct);

}  // namespace detip::native::entity

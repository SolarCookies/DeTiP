// entity_strategy_pinata_animal_pointtopointselector, native: the selector of the point to point strategies.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_selector_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStrategyCount = 4;

}  // namespace

// entityStrategyPinataAnimalPointToPointSelectorConstruct(strategy, scene): the selector of the point to point strategies, weighted for the
// actor's tag, built on its static table (the entries at 0x82BD26A0, the static runtime record at 0x83DBE264).
void entityStrategyPinataAnimalPointToPointSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene) {
  ConstructSubSelector(strategy, scene, kStrategyCount, kWeightsPointToPoint, kStrategyTablePointToPoint, &strategy->_pointToPoint._selector, strategy->_pointToPoint.runtimeTable);
}
DETIP_NATIVE(sub_824AFA40, entityStrategyPinataAnimalPointToPointSelectorConstruct);

}  // namespace detip::native::entity

#pragma once

// entity_strategy_pinata_animal_selector_support, native: what the animal's selector constructions share (stage 1
// entity_strategy_support2.h's ConstructSubSelector): a selector built from one of the static strategy tables, with
// the strategy weights the scene's tables give the actor's tag.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/table/table.h"
#include "game/table/table_types.h"

namespace detip::native::entity::strategy {

// The scene tables' strategy weights a selector takes (tableStrategyWeightsId_e: the pinata workspace's +36, +60, +84,
// +108, +132 and +156).
enum entityStrategyPinataAnimalWeightsId_e : uint32_t {
  kWeightsMain = 0,
  kWeightsRecreation = 1,
  kWeightsPointToPoint = 2,
  kWeightsPest = 3,
  kWeightsSubGarden = 4,
  kWeightsPlay = 5,
};

// The weights of the actor's tag in the scene's table of weightsId.
inline const uint16_t* SelectorWeights(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene, entityStrategyPinataAnimalWeightsId_e weightsId) {
  return table::tableStrategyWeightsGetWeights(app::appSceneGetStrategyWeights(scene, weightsId), Actor(strategy)->_pinata.tag);
}

// A sub selector's construction (every XSelectorConstruct): a descriptor ({count, the strategy weights of the actor's
// tag, the table's static runtime record, the table's entries}) and the selector built from it, its runtime entries at
// runtime. Native only: the custom strategies of the table come after its own when there are any (strategy_animal.h).
inline void ConstructSubSelector(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene, uint32_t count, entityStrategyPinataAnimalWeightsId_e weightsId, entityStrategyPinataAnimalTableId_e table, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntryInst_s* runtime) {
  entityStrategyPinataSelectorDesc_s desc{};
  desc.count = count;
  desc.weights = SelectorWeights(strategy, scene, weightsId);
  desc.staticTable = entityStrategyPinataAnimalTableStatic(table);
  desc.table = entityStrategyPinataAnimalTableEntries(table);
  entityStrategyPinataSelectorConstruct(strategy, selector, &desc, custom::ExtendSelector(strategy, table, &desc, runtime));
}

}  // namespace detip::native::entity::strategy

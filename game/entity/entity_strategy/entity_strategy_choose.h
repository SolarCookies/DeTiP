#pragma once

// entity_strategy_choose, native: an animal's strategy choosing what to do next with its own selector.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"

namespace detip::native::entity {

// The strategy picks something to do. Nonzero when it did.
inline int32_t DoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  return entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}

// The strategy tries to do one thing. Nonzero when it took it.
inline int32_t TryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId) {
  return entityStrategyPinataSelectorTryToDo(strategy, strategyId, &strategy->_selector);
}

}  // namespace detip::native::entity

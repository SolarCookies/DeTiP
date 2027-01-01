#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md 4.2): what the conditions of a program say of an animal.

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_program.h"

namespace detip::native::entity::custom {

// `variables` are the run's, or what one would start with. Parts are asked in order and no further than needed, so the
// draws of a chance are the same ones in every run.
bool Passes(entityStrategyPinataAnimalInst_s* strategy, const VariableValues& variables, const Condition& condition);

}  // namespace detip::native::entity::custom

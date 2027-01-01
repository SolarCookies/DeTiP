#pragma once

// The strategy asset (docs/native_fabric_strategies.md): a thing pinatas do, as a mod's file says it. Its kind is declared
// here, with what is checked of one file alone; strategy_compile.h turns a file into a program and the game's own code
// follows it (entity/entity_strategy/entity_strategy_custom).

#include <string_view>

namespace detip::native::modding::strategies {

inline constexpr std::string_view kStrategyType = "TiP/Strategy";

void DeclareStrategies();

// The programs of the assets that passed, given to the game before the first animal is made. By then every tag is there,
// so what names a missing one is said here.
void AddStrategies();

}  // namespace detip::native::modding::strategies

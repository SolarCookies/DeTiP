#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md 4.2, 5.3): what each kind of step has an animal do. The
// runner (strategy_runner.h) says which step it is at; here it is begun, asked every tick how it does, and broken off.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_program.h"

namespace detip::native::entity::custom {

enum class Result : uint8_t { kWaiting, kPassed, kFailed };

// The closest avatar in the garden that a find step looks for, null for none.
avatar::avatarInst_s* FindTarget(const entityStrategyPinataAnimalInst_s* strategy, const Step& step);

// The step the run is at begins. Steps that only look something up are over at once.
Result StartStep(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program);
// How the step under way is doing.
Result PollStep(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program);

// The step under way is broken off: the animal stops, and what the step holds is let go.
void StopStep(entityStrategyPinataAnimalInst_s* strategy, Run& run);
// Everything the run holds is let go, what goes on beside its steps too.
void LetGo(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program);

}  // namespace detip::native::entity::custom

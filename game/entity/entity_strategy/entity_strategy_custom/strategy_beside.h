#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md 5.3): the effect, sound and say steps. None holds the
// animal up: what they start goes on beside the steps after them, until its own end, the seconds its step gives it or the
// end of the run, however that comes.

#include <vector>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_program.h"

namespace detip::native::entity::custom {

// What a step has shown or heard begins; what the same step started before ends. An animal has one sound and one bubble at a
// time.
void StartBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program, int32_t step);
void TickBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program, float seconds);
void StopBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program);

// Whether a step is one of these.
bool IsBeside(const Step& step);

// The animal goes and leaves nothing on the screen; its emitters and sounds go with it.
void ForgetBeside(Run& run, const Program& program);

// What of it a save keeps: the game saves no effects, sounds and bubbles, so a loaded run starts these again. The others were
// about to end by themselves.
std::vector<Beside> SavedBeside(const Run& run, const Program& program);
void RestartBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program);

}  // namespace detip::native::entity::custom

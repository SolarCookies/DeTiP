#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md): the runner, which follows a program
// (strategy_program.h) for an animal. It is the set of functions the game's tables call a strategy through, the same
// for every program: the program is the one of the animal's current strategy id. A program steers the animal only as
// the game's own strategies do, through its mind's goals and its move.
//
// A step whose target goes away fails. An interrupt the program has a step for (InterruptRule) takes it there.
//
// A watchdog keeps a bad program from harming the game. A step past its time fails, a program past its time ends, and
// one that goes round without waiting is a fault: it is dropped, blocked for the animal for five minutes, and after
// five faults off for all. The last two are reported, with the mod, the asset and the step (fabric/report.h).

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::entity::custom {

// The scores of a custom strategy, asked by its id: the table's score functions are not told which entry they are for.
float CanDo(entityStrategyPinataAnimalInst_s* strategy, int32_t id);
float IntendToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t id);

// The slots of every custom entry.
void Init(entityStrategyPinataAnimalInst_s* strategy);
void Tick(entityStrategyPinataAnimalInst_s* strategy);
void Release(entityStrategyPinataAnimalInst_s* strategy);
void ExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);

// Every step in the log, for the --strategy test option.
void SetTrace(bool trace);

}  // namespace detip::native::entity::custom

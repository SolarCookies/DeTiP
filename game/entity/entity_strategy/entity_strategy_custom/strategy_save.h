#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md 7): what a save keeps of them. In the game's own
// fields an animal in a custom strategy is written as one that stands (SaveScope, strategy_animal.h), so any save loads
// without the mod. Beside them goes a structure of its own, only for an animal with something to say: the run under way
// (the strategy's key and version, the step, the seconds and the variables; the target is the game's own) and how long
// each custom strategy stays blocked for it.
//
// At its first tick after a load the animal goes on at the saved step. When the mod is missing, or its strategy has
// another version or no such step, it stands and chooses again. What cannot be used is kept as it was read and written
// into every later save: the blocked times of a missing mod count again once it is back, and the run, marked as left,
// stays until the animal runs a custom strategy again.

#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/serialise/serialise_types.h"

namespace detip::native::entity::custom {

// The structure written or read, at the end of the animal's strategy in the save.
void SerialiseKept(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInst_s* strategy);

// Called at the start of each tick of the animal. In the first one after a load what was read is put to use.
void ResumeKept(entityStrategyPinataAnimalInst_s* strategy);

// The animal starts a run: one it had left is not kept any longer.
void DropLeftRun(const entityStrategyPinataAnimalInst_s* strategy);

// The animal goes, or a new one takes its place.
void ForgetKept(const entityStrategyPinataAnimalInst_s* strategy);

}  // namespace detip::native::entity::custom

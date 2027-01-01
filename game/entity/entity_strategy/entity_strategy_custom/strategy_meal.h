#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md 5.3): the eat step. A meal is the game's own: GetFood
// says whether the animal eats a food and the Eat sub strategy walks there, claims it and eats, so a meal feeds, poisons and
// makes variants as any other does. This keeps the two apart from the strategy GetFood they belong to, and lets the food go
// whatever way a meal is left.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::entity::custom {

enum class Meal : uint8_t { kGoesOn, kEaten, kLeft };

// The animal sets out for what there is to eat of `food`, or with none for the closest food it accepts. False when it
// eats nothing of it, another animal has it or there is no way there. An animal is never food here: that is a hunt.
bool StartMeal(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* food);
Meal TickMeal(entityStrategyPinataAnimalInst_s* strategy);

// The meal under way is broken off: the food is free for others again. What was bitten already counts as eaten; that is
// the answer.
bool LeaveMeal(entityStrategyPinataAnimalInst_s* strategy);

}  // namespace detip::native::entity::custom

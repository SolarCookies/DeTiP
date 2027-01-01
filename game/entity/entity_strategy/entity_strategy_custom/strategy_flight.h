#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md 5.3): the fly, fly_about and land steps. They are made of
// the goals the game's own FlyAround gives an animal: take off, fly about, land at a point, and land anywhere when that
// fails. A flight always ends on the ground, so the steps after it can count on that.

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_steps.h"

namespace detip::native::entity::custom {

// The animal takes off and lands in front of the target, or passes at once when it is there already. It flies to where the
// target is now. Fails for an animal that cannot fly.
Result StartFlightTo(entityStrategyPinataAnimalInst_s* strategy, Run& run, avatar::avatarInst_s* target);

// The animal flies about for some seconds and lands near where it took off. Fails for one that cannot fly.
Result StartFlightAbout(entityStrategyPinataAnimalInst_s* strategy, Run& run, float seconds);

// An animal in the air lands close by; one on the ground passes at once.
Result StartLanding(entityStrategyPinataAnimalInst_s* strategy, Run& run);

// How a flight or a landing is doing. One that did not come down where it should passes for a failure, once it is down.
Result PollFlight(entityStrategyPinataAnimalInst_s* strategy, Run& run);

// The flight is over or broken off. The animal may still be in the air: what it does next brings it down.
void EndFlight(entityStrategyPinataAnimalInst_s* strategy, Run& run);

}  // namespace detip::native::entity::custom

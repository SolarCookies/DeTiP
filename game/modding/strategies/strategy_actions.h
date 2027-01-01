#pragma once

// The actions a strategy's step can have a pinata play (docs/native_fabric_strategies.md 4.2): the body states that only
// play an animation, and which species have the animation for each. A species without it stands up again at once.

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace detip::native::modding::strategies {

// Every action, by its name without the prefix ("Cheer"), sorted.
std::span<const std::string> ActionNames();

// Those an animal or a helper has an animation for, sorted. A mod's species has those of the species it is made from.
const std::vector<std::string>& ActionsOf(int32_t species);

// Whether it has the animation of eating, without which the game never lets it eat.
bool CanEat(int32_t species);

// Whether it has the animation of flying, without which it never leaves the ground.
bool CanFly(int32_t species);

}  // namespace detip::native::modding::strategies

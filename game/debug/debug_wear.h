#pragma once

// debug wear, native only: the --wear test option. At a second of the run every animal of a kind in the garden is given an
// accessory, as Bart's shop puts one on, so a hidden run can look at how it is worn. One a species has no model of, or whose
// place on the animal is taken, is said and left out. Not part of the original game.
//
// Given in a route ("option --wear 5:65:2007", docs/native_routes.md). The seconds are the game clock's (platform_time.h,
// GameNow), as --romance's.

#include <string_view>

namespace detip::native::debug {

// The accessories to give, from a list such as "5:65:2007,20:65:1908": the second, the animals' tag and the accessory's,
// commas between. A 0 for the accessory takes off all they wear. False when the list does not read; then none is given.
bool debugWearConfigure(std::string_view list);

// Called each frame beside debugMealTick (meAppTickCallback): each accessory whose second has come is given once.
void debugWearTick();

}  // namespace detip::native::debug

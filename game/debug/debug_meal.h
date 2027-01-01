#pragma once

// debug meal, native only: the --meal test option. At a second of the run a food is put down before a garden's animal,
// which is sent to eat it as the player sends one (the end of a directed walk, meEndOfPathEatTarget), so a hidden run can
// look at what a meal does. The animal has to like it: its diet is asked as ever. Only a grown
// resident is asked, the one that had the fewest of the list's meals. Not part of the original game.
//
// Given in a route ("option --meal 20:96:1619", docs/native_routes.md). The seconds are the game clock's
// (platform_time.h, GameNow), as --romance's.

#include <string_view>

namespace detip::native::debug {

// The meals to serve, from a list such as "20:96:1619,40:96:1355": the second, the animal's tag and the food's, commas
// between. False when the list does not read; then none is served.
bool debugMealConfigure(std::string_view list);

// Called each frame beside debugStrategyTick (meAppTickCallback): each meal whose second has come is put down once, and the
// animal asked every frame until it goes for it.
void debugMealTick();

}  // namespace detip::native::debug

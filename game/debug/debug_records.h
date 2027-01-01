#pragma once

// debug records, native only: the --records test option. At a second of the run the player is given what the game keeps of a
// species once it was earned: its Master Romancer award and its three variants. For what asks for them (a mod's world whose
// visitors need them, docs/native_fabric_worlds.md 14.7), which would take hours of play. With list in a species' place the log
// says which of them the player has. Not part of the original game.
//
// Given in a route ("option --records 5:96", docs/native_routes.md). The seconds are the game clock's (platform_time.h,
// GameNow), as --meal's.

#include <string_view>

namespace detip::native::debug {

// The species to give records of, from a list such as "5:96,8:65": the second and the species' tag or list, commas between. False when
// the list does not read; then none is given.
bool debugRecordsConfigure(std::string_view list);

// Called each frame beside debugMealTick (meAppTickCallback): each species whose second has come has its records given once.
void debugRecordsTick();

}  // namespace detip::native::debug

#pragma once

// debug harm, native only: the --harm test option. At a second of the run a garden's animals of a tag are made ill, fight, or
// are looked at by a ruffian, through the calls the game does it with, and the log says whether they took it, so a hidden run
// can tell which of them a rule spares. Not part of the original game.
//
// Given in a route ("option --harm 20:96:sick", docs/native_routes.md). The seconds are the game clock's (platform_time.h,
// GameNow), as --romance's.

#include <string_view>

namespace detip::native::debug {

// The harms to do, from a list such as "20:96:sick,30:96:fight:60,40:96:ruffian": the second, the animals' tag, the harm and
// for a fight the other one's tag, commas between. False when the list does not read; then none is done.
bool debugHarmConfigure(std::string_view list);

// Called each frame beside debugWearTick (meAppTickCallback): each harm whose second has come is done once.
void debugHarmTick();

}  // namespace detip::native::debug

#pragma once

// debug romance, native only: the --romance test option (app/main.cpp). From a second of the run two grown residents
// of a tag that are out of their homes start a romance, as when the player directs one onto the other and it gets
// there (meEndOfPathMateWithTarget: the Mate strategy with the directing player's key). Until two such residents are
// free it tries again each frame, so a hidden test run does not depend on where the animals happen to be. What follows
// (the flirt, the mini game, the walk home, the cut scene, the eggs) is the game's own. Not part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --plant-seed's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The romances to start, from a list such as "130:19": the second of the run, a colon and the species' tag. False when
// the list does not read; then none are started.
bool debugRomanceConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugTimeTick): each romance whose second has come starts once
// two of its residents can.
void debugRomanceTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug

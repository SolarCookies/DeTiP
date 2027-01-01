#pragma once

// debug prop, native only: the --place-prop test option (a route's option step or the command line, debug_options.h).
// At a second of the run a prop (or any pinata item) of a tag is made in the played garden at the cursor, moved by an
// offset across the ground, as the game makes a garden item (spawn_supportPinataCreateGeneral, owned by nobody), so a
// hidden run can show lanterns, lamp posts and totems a garden has not bought yet. Only the placing is the test's: the
// item then lives, draws and lights as the game's own. A ruffian (390 to 393) or Professor Pester (403) is queued with
// the garden's ruffians controller as a visitor instead, and walks in as they do. Not part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --plant-seed's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The props to place, from a list such as "40:730:60:0,41:761:-60:0": the second of the run, the tag, and the offset
// across the ground from the cursor (x and z, optional). False when the list does not read; then none are placed.
bool debugPropConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugPlantTick): each prop whose second has come is placed.
void debugPropTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug

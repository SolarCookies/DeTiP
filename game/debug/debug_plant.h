#pragma once

// debug plant, native only: the --plant-seed test option (app/main.cpp). At a second of the run the seed of a tag closest
// to the garden's cursor is planted where it lies, as the cursor planting a seed it drops does
// (entityAvatarPinataSeedSetActionPlant, cursor_marker_place.cpp): it falls, and grows its plant where it lands when the
// ground there takes it. So a hidden test run can grow a plant from a seed without steering a seed into a seed hole.
// Only the planting is the test's: how the seed lands and the plant grows is the game's own. Not part of the original
// game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --cursor-to's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The seeds to plant, from a list such as "300:444,420:444": the second of the run, a colon and the tag of the seed. False
// when the list does not read; then none are planted.
bool debugPlantConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugCursorTick): each planting whose second has come plants the
// seed of its tag closest to the cursor. One with no such seed in the scene yet is tried again the next frame.
void debugPlantTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug

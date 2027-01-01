#pragma once

// debug camera, native only: the --camera-tool test option (app/main.cpp). From a second of the run the shown cursor
// takes out the camera tool (cursorInstOpenToolEx with the camera's kind, as its hot swap does), so a hidden test run
// reaches the camera without the tool menu; an input script then takes the photo with the shutter's button. Not part of
// the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --romance's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The seconds to take the camera out at, from a list such as "120,150.5". False when the list does not read; then the
// camera is not taken out.
bool debugCameraToolConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugDisintegrateTick): the camera taken out at each second
// that has come, once the garden has a shown cursor.
void debugCameraToolTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug

#pragma once

// debug drop, native only: the --drop-file test option (app/main.cpp). At a second of the run a file is dropped on the
// window, as the player drops a picture (game/photos/photo_gallery.h), which a hidden run has no other way to do. Not part of
// the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --camera-tool's.

#include <string_view>

namespace detip::native::debug {

// The file to drop, from "120:C:/pictures/a.png": the second of the run, a colon and the path. Each use adds one. False when
// it does not read; then none is added.
bool debugDropConfigure(std::string_view entry);

// Called each frame beside debugCrateTick (meAppTickCallback): each file whose second has come is dropped.
void debugDropTick();

}  // namespace detip::native::debug

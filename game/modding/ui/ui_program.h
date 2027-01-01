#pragma once

// What the mods' windows are given of the game (fabric/ui/program.h): pictures decoded and drawn, a folder shown, the
// installed game's files (ui_library.h), its sounds and its models and effects on a stage (stage/stage_game.h).

#include "fabric/ui/program.h"

namespace detip::native::modding::ui {

fabric::ui::Program MakeProgram();

}  // namespace detip::native::modding::ui

#pragma once

// settings cursor page, native only: the PC settings' Cursor page (stage 1 game_ui/cursor_page.cpp,
// docs/native_settings.md, The Cursor page): the player's cursor colours (game/cursor/cursor_colours.h), the game's own,
// Basic's three or Advanced's 32, each colour picked by its hue, saturation and brightness, with the ring drawn beside
// the board as it will look.

#include <vector>

#include "game/settings/settings_canvas.h"
#include "game/settings/settings_game_options.h"

namespace detip::native::settings {

// The page's rows, which change with the mode and the part picked (the screen makes the page again each frame). Their
// changes go through settingsSet, so a recording keeps them as settings.
std::vector<GameOption> settingsCursorPageRows();

// The ring beside the board, the parts a change reaches lit; a click on a wedge's top or base picks it.
void settingsCursorPageDrawBeside(Canvas& canvas);

}  // namespace detip::native::settings

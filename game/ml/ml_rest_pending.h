#pragma once

// ml, native: what the rest of game/ml calls that has no native version yet.

#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::movie {

struct moviePlayerWmv_s;

// The movie player's size (52 bytes on the guest) and its windowed flag (+8); moviePlayerWmvSetFullscreen(player)
// (sub_8224CE80): the player set to fill the screen.
uint32_t moviePlayerWmvGetSize();
void moviePlayerWmvSetWindowed(moviePlayerWmv_s* player, uint32_t windowed);
void moviePlayerWmvSetFullscreen(moviePlayerWmv_s* player);

}  // namespace detip::native::movie


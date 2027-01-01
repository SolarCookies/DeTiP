#pragma once

// ground save, native only: the mods' packets on a ground as a garden's save keeps them (docs/native_fabric_packets.md
// 6.2), in the old build's format, so its gardens' parts and these read alike:
//
//   {"format": 1, "Sand": [{"row": 54, "runs": [[60, ""], [5, "ModelProbe/RedSand"], [64, ""]]}]}
//
// A row is a grid x and its runs go along z; an empty path is the game's own ground. The ground's fields are in the save's
// own blocks, so without this part, or without the mods, the garden has the same ground in the game's looks.
//
// Game thread.

#include <string>
#include <string_view>

#include "game/modding/packets/ground_layer.h"

namespace detip::native::modding::packets {

// The part for a ground; empty when none of the mods' lies on it.
std::string SaveGround(const Ground* ground);

// Lays what a part says over a ground whose fields have loaded, in place of what lay there; empty text for nothing. A
// packet that is not loaded, or is one of another base now, shows as the game's and is saved again as it was, so its look
// comes back with it.
void RestoreGround(const Ground* ground, std::string_view text);

}  // namespace detip::native::modding::packets

#pragma once

// The mazes of romances that mods make (docs/native_fabric_mazes.md): each Romance Maze asset as a maze of the game's, for a
// species that names it (pinatas/pinata_asset.h) or in place of one of the game's.

#include <cstdint>
#include <string>
#include <string_view>

namespace detip::native::modding::mazes {

// Makes the mazes of the loaded mods. In `makeAssets` (modding_features.h), before the species that name them.
void MakeMazes();

// The game's name of a mod's maze, by the path of its asset. Empty when there is none.
std::string MazeAt(std::string_view path);

// The maze a romance plays where the game would play `aid`: the mod's that replaces it, else that one.
const uint8_t* MazeInPlaceOf(const uint8_t* aid);

}  // namespace detip::native::modding::mazes

#pragma once

// The Romance Maze asset (docs/native_fabric_mazes.md), the old mod system's: the ground of a maze, its bombs and hearts,
// where the player starts and the mate waits, and how long it lasts. Its kind is declared in names/names_assets.cpp with its
// fields. Here is what is checked of one file, and the form the game's own mazes have on disk. mazes.h makes the mazes.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::native::modding::mazes {

inline constexpr std::string_view kMazeType = "TiP/RomanceMaze";

// What would keep the maze from loading or from being won, a line each.
std::vector<std::string> CheckMaze(const std::string& text);

// The file of the game's asset `name` ("aid_misc_pinata_mateminigame_...") for the fields of a Romance Maze asset that passed
// its checks.
std::vector<uint8_t> MazeFile(std::string_view name, const nlohmann::json& maze);

}  // namespace detip::native::modding::mazes

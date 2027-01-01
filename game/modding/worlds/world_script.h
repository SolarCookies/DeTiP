#pragma once

// The level script of a mod's world (docs/native_fabric_worlds.md 14.5), made from the scripts of the game's worlds: the
// operations of a trap area with the scenery and size of the world it is made from, and its own backdrop, weather and light.
// No state of the game is read here: the scripts are given as the install has them.

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "game/modding/worlds/world_file.h"

namespace detip::native::modding::worlds {

// A world of the game's a mod's can be made from.
struct GameLevel {
  std::string_view world;    // "TiP/Desert"
  std::string_view script;   // its level's
  std::string_view markers;  // its level's objects
  std::string_view weather;  // the script in it that has its sky and weather
  int32_t like = 0;          // the scene id of the trap area a world made from it is like
};
// Null for a world no other can be made from.
const GameLevel* GameLevelOf(std::string_view world);

struct LevelNames {
  std::string script;
  std::string markers;
  std::string backdrop;  // the model's whole name; empty for the level's own
};

// The script's file. `read` gives an installed script by its name. Null, with *why, for a level whose scripts are not as the
// game's are.
nlohmann::json MakeLevelScript(const GameLevel& from, const GameLevel& weather, const LevelNames& names, const WorldLight& light, const std::function<nlohmann::json(std::string_view name)>& read, std::string* why);

}  // namespace detip::native::modding::worlds

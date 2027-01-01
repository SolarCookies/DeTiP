#pragma once

// What a mod's world says of itself beside its objects (docs/native_fabric_worlds.md 14.2): the fields the game declares for a
// world's file, read and checked. No state of the game is read here.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::modding::worlds {

using Colour = std::array<uint8_t, 3>;

// The level's colours of light and fog; one left out is the template's.
struct WorldLight {
  std::optional<Colour> sun;      // what the sun lights
  std::optional<Colour> ambient;  // what it does not reach
  std::optional<Colour> models;   // the same for pinatas and objects, added to theirs
  std::optional<Colour> fog;
  std::optional<double> fogOpacity;
};

// What the player must have of a species before it comes.
enum class Need : uint8_t { kMasterRomancer, kVariant1, kVariant2, kVariant3 };

// Who comes to a world: one entry of its list.
struct WorldVisitor {
  std::vector<std::string> species;  // their names; empty for every species
  std::vector<int32_t> tags;         // the tags of those the game knows, once there are tags (mod_worlds.cpp)
  std::string variant;               // the custom variant they are; empty for none
  std::vector<Need> needs;
  std::vector<std::string> bait;     // the items that catch it, by name; empty for what the species likes
  std::vector<int32_t> baitTags;     // their tags, as `tags`
  int64_t weight = 10;               // how often a trap nobody watches catches it, beside the others
};

struct WorldFile {
  std::string title;     // its name; empty in a file without one
  std::string about;     // what its sign says of it
  std::string backdrop;  // a model of the game's by its name, or a Model asset's path; empty for the template's
  std::string weather;   // the game's world whose weather it has; empty for the template's
  WorldLight light;
  std::string nobodyYet;  // what a player is told who comes while nobody of the list can
  std::optional<std::vector<WorldVisitor>> visitors;  // none in the list for nobody; without a list the template's species come
};

// Declares the fields. Before the mods are read.
void DeclareWorldFile();

// The fields as LoadedWorld::json has them. What is wrong with one is a line in `problems`, and it is left out.
WorldFile ReadWorldFile(std::string_view json, std::vector<std::string>& problems);

}  // namespace detip::native::modding::worlds

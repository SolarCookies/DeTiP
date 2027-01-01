#pragma once

// Map edits (docs/native_fabric.md, Map edits): the worlds and the kinds of edit the game declares
// (fabric/content/content.h), and the enabled mods' map edits as they were loaded. Nothing is made here: the game asks
// for a world's edits as it makes the world's level (WorldEdits, docs/native_fabric_worlds.md) and says what went wrong
// with them.

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/content/values.h"

namespace detip::native::fabric::content {

// A kind of map edit the game declared, its properties as a struct's fields are.
struct MapEditKind {
  std::string path;
  std::string help;
  bool transform = false;
  std::vector<Property> properties;
};

std::shared_ptr<const MapEditKind> FindMapEditKind(std::string_view path);
// The game's kinds' paths, as declared.
std::vector<std::string> MapEditKindPaths();

// Every world: the game's, as declared, then the loaded mods' (docs/native_fabric.md, Worlds).
std::vector<WorldDecl> Worlds();
bool HasWorld(std::string_view path);
// A loaded mod's world: the world it's built on, a game's or another mod's; empty for a world of the game's or none.
std::string WorldBase(std::string_view path);
// The world the game says it's in now, empty for none.
std::string CurrentWorld();

// Loads the worlds and the map edits of the loaded mods (asset_registry.h), in load order, after their classes. A world
// that's there already keeps what it was made with; its next entry has the new ones.
void LoadMapEdits();

// What went wrong the last time an edit was made (a spawn the class refused, a kind that found nothing to change), empty
// when it was made. Any thread.
std::string MapEditProblem(std::string_view path, std::string_view edit);

}  // namespace detip::native::fabric::content

#pragma once

// The mods' part of a world's save (fabric/content/content.h, WorldSaveData): what's kept beside the saved avatars.

#include <functional>

#include <nlohmann/json.hpp>

#include "fabric/content/avatars.h"

namespace detip::native::fabric::content {

// A saved avatar whose world goes while the save it's in goes on (a trap area the player leaves): it's a record from now
// on, until that world is entered again.
void KeepSavedAvatar(const SavedAvatar& avatar);

// The mods' own data in the world's save, an object of each mod's by its folder: what the Lua VM's rex.world_data
// holds (lua::SaveWorldData) and takes back as a world loads. Without a source the data a world loaded with is kept as
// it was and saved again.
struct ModDataSource {
  std::function<nlohmann::json()> save;
  std::function<void(const nlohmann::json& mods)> restore;
};

// Set once, before the mods start.
void SetModDataSource(ModDataSource source);

}  // namespace detip::native::fabric::content

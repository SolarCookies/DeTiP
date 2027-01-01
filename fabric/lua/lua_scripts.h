#pragma once

// Lua mods: each enabled mod's scripts folder, run in one shared VM, which is only made when a mod has scripts.
//
//   mods/MyMod/scripts/main.lua
//   mods/MyMod/scripts/lib/util.lua   -- require("lib.util")
//
// Every .lua directly in scripts runs at load, by file name, then the scripts compiled beside the mod's assets
// (Leaf.graph.lua). Mods load in load order, so a later mod's listeners run after an earlier one's.
//
// The scripts' time is the seconds the fabric is ticked with and their random numbers start from one seed, so a replay
// runs them as the recording did.

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/mods.h"

namespace detip::native::fabric::lua {

struct ScriptMod {
  std::string name;  // the mod's folder
  std::vector<std::string> files;
  std::string error;  // the first failure, if one failed
};

void Start(const std::vector<ModInfo>& mods);
// Drops every listener, timer and avatar the scripts made and the VM with them.
void Stop();
bool Running();
const std::vector<ScriptMod>& Loaded();

// Moves the scripts' clock on, and runs the watchers of the settings that changed. Each frame, before the frame event.
void Advance(double seconds);

// The mods' world data (lua_world_data.cpp, rex.world_data) for the world's save: an object of each mod's data by its
// folder, the mods without a table now included as they were loaded. Restoring replaces it all, filling the tables the
// mods have in place; an empty object empties them. Both on the thread the world is saved and loaded on.
nlohmann::json SaveWorldData();
void RestoreWorldData(const nlohmann::json& mods);

}  // namespace detip::native::fabric::lua

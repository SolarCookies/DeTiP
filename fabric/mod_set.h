#pragma once

// The mod set's identity: one number for everything the loaded mods have that can change what the game does, so a
// recording can tell the mods it was made with from the ones there now, two players can tell whether they may meet, and a
// save can say what it was made with. The same mods give the same number on every PC, wherever their folder is.
//
// In it: the mods' folders in load order, their assets that can change the simulation (AssetTypeDecl::simulation), as
// their JSON says rather than as it's laid out, their scripts, their settings' values and the models their worlds stand
// on. Not in it: textures, materials, texts and their translations, help, pictures, and assets that were refused, so a
// recolour or a translation keeps nobody apart. An asset of a kind this version doesn't know counts, as nobody can say
// what it does.
//
// It tells an honest player's mistake, not a cheat's.

#include <cstdint>
#include <string>
#include <vector>

#include "fabric/mods.h"

namespace detip::native::fabric {

struct ModSetEntry {
  std::string folder;
  std::string name;
  std::string version;
  // What of it can change the simulation; 0 for a mod nothing of which can.
  uint64_t hash = 0;
};

struct ModSet {
  // 0 when nothing the mods have can change the simulation, as without mods.
  uint64_t hash = 0;
  // Every loaded mod, in load order.
  std::vector<ModSetEntry> mods;
};

// The identity of the loaded mods. Once everything has loaded and the scripts have added their settings.
ModSet MakeModSet(const std::vector<ModInfo>& mods);

// The hash as text ("0f3a..."), 16 digits.
std::string HashText(uint64_t hash);
// "MyMod 1.2, Other": the set as a message lists it, the mods that matter to the simulation only; empty for none.
std::string Describe(const ModSet& set);

}  // namespace detip::native::fabric

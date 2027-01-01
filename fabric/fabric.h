#pragma once

// The fabric: what loads mods for a game (docs/native_fabric.md). The game declares what mods may use (game_api.h,
// content/content.h), starts it once before it reads any content of its own, and ticks it once each frame.
//
//   DeclareAssetType({...});                         // and the rest of the declarations
//   if (fabric::Start({.mods_dir = folder})) ...     // the assets are read, the scripts have run
//   for (const GameAsset& asset : GameAssets("TiP/Packet")) ...
//   fabric::Tick(seconds);                           // each frame, on the game's thread
//
// Without an enabled mod nothing starts: Running stays false, every list of assets holds the game's own alone, and Tick
// does nothing.

#include <filesystem>
#include <string>
#include <vector>

#include "fabric/mod_set.h"
#include "fabric/mods.h"

namespace detip::native::fabric {

struct Options {
  // The folder the mods' folders are in.
  std::filesystem::path mods_dir;
  // The game's version, for a mod's min_game_version and rex.version; empty to skip the check.
  std::string game_version;
};

// Loads the enabled mods: their assets, then their scripts. What's wrong with one is reported (report.h) and never stops
// the others or the game. True when a mod loaded. Once, on the thread that will tick the fabric; nothing is loaded again
// while a game runs, as what the simulation reads must not change under it.
bool Start(Options options);
// Drops the scripts and the avatars. The assets stay readable. On the same thread.
void Stop();
bool Running();

// The mods' step of a frame: the patches and the avatars they adopted, then the scripts' timers and "frame" listeners.
// The mods' own avatars tick with their objects in the game (content/content.h, AvatarTicked). `seconds` is the time the game steps by, so a replay runs the mods as its recording did.
void Tick(double seconds);

// The mods that loaded, each after the ones it depends on; and the enabled ones that couldn't, with why.
const std::vector<ModInfo>& LoadedMods();
const std::vector<RefusedMod>& RefusedMods();
// One loaded mod by its folder, ignoring case; null for none.
const ModInfo* FindLoadedMod(std::string_view folder);

// The loaded mods' identity (mod_set.h), made as they loaded.
const ModSet& LoadedModSet();

const std::string& GameVersion();

}  // namespace detip::native::fabric

#pragma once

// modding features, native only: each part of the game that mods can add to (variants, species, strategies, packets) is
// a line in the table of modding_features.cpp, with what it does at each step of the start. The steps run in this order,
// each one for every feature before the next:
//
//   declare      its asset types, structs, enums and tables (fabric/content/content.h), before any mod is read
//   (the mods are read: their assets first, then their scripts run)
//   tags         the tags the mods' assets add; the registry is then frozen
//   makeAssets   what the game reads through its asset service, made from the mods' assets
//   ready        anything that needs the others done; the game's main starts next
//
// A step a feature has no part in is left out. Without mods only `declare` runs, so a feature's reads find the game's
// own assets alone.

#include <span>
#include <string_view>
#include <vector>

#include "game/tags/tags.h"

namespace detip::native::modding {

struct feature_s {
  const char* name = "";
  void (*declare)() = nullptr;
  void (*tags)(std::vector<tags::ModTag>& tags) = nullptr;
  void (*makeAssets)() = nullptr;
  void (*ready)() = nullptr;
  // Each frame, before the game's actors tick and before the mods' scripts (modding.h, Tick), while mods are loaded.
  void (*tick)(float seconds) = nullptr;
  // The player is in another of the mods' worlds ("TiP/Garden", modding_world.h): entered once its clock is there and what
  // the mods keep in its save is back, left before the next is entered.
  void (*worldEntered)(std::string_view world) = nullptr;
  void (*worldLeft)(std::string_view world) = nullptr;
};

std::span<const feature_s> Features();

}  // namespace detip::native::modding

#pragma once

// The pinata asset (docs/native_fabric_pinatas.md 5.1): a new species of a mod. It can start from one of the game's, and then
// has all of it that the file leaves out; without one it has what the game's pinatas share (things/thing_defaults.h). Its kind
// is declared here, with what is checked of one file alone and what is doubted once every mod is read. pinata_register.h
// makes the species.

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string_view>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "game/modding/things/thing_asset.h"
#include "game/tags/tags.h"

namespace detip::native::modding::pinatas {

inline constexpr std::string_view kPinataType = "TiP/PinataSpecies";  // "TiP/Pinata" is the class of a pinata's avatar

struct Pinata : things::Thing {
  std::optional<int64_t> sweets;
  std::optional<std::array<int64_t, 3>> variantPrice;
  std::map<int32_t, nlohmann::json> requirements;  // by the game's index: steps, or the path of a Requirement asset
  std::map<int32_t, nlohmann::json> diet;          // by the game's index: names of tags and tag groups
  std::optional<tags::Region> region;
  std::string home;  // the name of a home, or of a species whose home it shares; empty for none
  std::string maze;  // the name of the species whose maze it plays, or the path of a Romance Maze asset; empty for none
  std::string egg;   // the name of an egg or of the species whose egg it is, or the path of a Texture asset; empty for none
};

// An asset that passed its checks.
Pinata ReadPinata(const fabric::content::GameAsset& asset);

void DeclarePinatas();

}  // namespace detip::native::modding::pinatas

#pragma once

// A strategy asset turned into the program the animals follow (docs/native_fabric_strategies.md 4 and 5.1): its names
// become the game's numbers, its steps are linked, and everything wrong with it is said at once, each line naming the
// step.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_program.h"

namespace detip::native::modding::strategies {

struct Compiled {
  entity::custom::Program program;    // without its key, mod and asset
  std::vector<std::string> problems;  // any of them keeps the strategy out
  std::vector<std::string> doubts;
};

// What may be asked of the names in the file. While the mods are read (kOneFile) the tags of the others are not there yet:
// a tag nobody knows is let through, and there are no doubts.
enum class Knowledge : uint8_t { kOneFile, kEverything };

// `text` is the asset's JSON with every field of its type (strategy_asset.cpp).
Compiled Compile(std::string_view text, Knowledge knowledge);

}  // namespace detip::native::modding::strategies

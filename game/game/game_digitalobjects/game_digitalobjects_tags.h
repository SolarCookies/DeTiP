#pragma once

// game_digitalobjects_tags, native only: the mod tags in the delivered crates' data (docs/native_tags.md 3.9). A
// delivered crate is kept as its packed create message, in memory and in the profile. Beside the crates the profile
// keeps the key of every mod tag in them, and a load writes the ids the keys have now into the messages. A crate that
// holds a missing mod's thing is not handed to the game: it waits here, is written back with every save of the profile
// and is delivered once the mod is back.

#include <cstdint>
#include <vector>

#include "game/game/game_digitalobjects.h"

namespace detip::native::game {

// The bit a crate's create params start at in its data: past the 40 byte header.
inline constexpr uint32_t kDigitalObjectParamsBit = 320;

// A delivered crate as the profile's settings hold it: its record and its data.
struct DeliveredCrate {
  gameDigitalObjectsCrateRecord_s record{};
  std::vector<uint8_t> data;
};

// The keys of the mod tags in the crates the game holds now, with the waiting crates; empty when there are neither.
std::vector<uint8_t> gameDigitalObjectsTagsSave();

// What the profile kept of its crates' tags: the saved crates in, in their order, the ones to deliver out, those whose
// mod is back after them. The others wait.
std::vector<DeliveredCrate> gameDigitalObjectsTagsLoad(std::vector<DeliveredCrate> crates, const std::vector<uint8_t>& saved);

// Another player: nothing waits.
void gameDigitalObjectsTagsClear();

}  // namespace detip::native::game

#pragma once

// game_live_search, native: the search values asset's record (docs/native_install.md 10.4, Misc as native records),
// apart from game_live_types.h so the misc loader can fill it without the live module's other headers.

#include <cstdint>

namespace detip::native::game {

// gameLiveSearchValues_s: the search values asset (aid_misc_pinata_search_values), the data assetManOpen gives for it
// (docs/native_install.md 10.4, Misc as native records): the garden level thresholds of the level band context, the
// json's values.
inline constexpr uint32_t kGameLiveLevelThresholds = 4;
struct gameLiveSearchValues_s {
  uint32_t thresholds[kGameLiveLevelThresholds];
};

}  // namespace detip::native::game

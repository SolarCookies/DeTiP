// misc_check's kind checks of Live (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/game_live/game_live_search_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckSearchValues(Check& c, const void* data) {
  const auto& r = *static_cast<const game::gameLiveSearchValues_s*>(data);
  for (uint32_t i = 0; i < game::kGameLiveLevelThresholds; ++i) c.U32(i * 4, r.thresholds[i], "thresholds");
}

constexpr KindCheck kChecks[] = {
    {"search values", CheckSearchValues},
};

}  // namespace

std::span<const KindCheck> ChecksLive() {
  return kChecks;
}

}  // namespace detip::tests::misc

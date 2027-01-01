// misc_check's kind checks of Player (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/player/player_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckPlayerParams(Check& c, const void* data) {
  const auto& r = *static_cast<const player::playerParams_s*>(data);
  c.T(0, 128, r.levelTitles, "levelTitles");
  c.T(128, 128, r.levelPoints, "levelPoints");
  c.T(256, 128, r.awardPoints, "awardPoints");
  c.T(384, 128, r.experienceBar, "experienceBar");
}

void CheckPlayerLevelPoints(Check& c, const void* data) {
  const auto& r = *static_cast<const player::playerLevelTable_s*>(data);
  c.Count("levels", c.Size() / 8, r.levels.size());
  for (size_t i = 0; i < r.levels.size(); ++i) {
    c.U32(i * 8, r.levels[i].points, "points");
    c.U32(i * 8 + 4, r.levels[i].category, "category");
  }
}

void CheckPlayerAwardPoints(Check& c, const void* data) {
  const auto& r = *static_cast<const player::playerAwardPoints_s*>(data);
  for (uint32_t i = 0; i < player::kAwardKinds; ++i) c.U32(i * 4, r.byKind[i], "byKind");
  c.U32(0x1C, r.hour, "hour");
  c.U32(0x20, r.day, "day");
}

constexpr KindCheck kChecks[] = {
    {"player params", CheckPlayerParams},
    {"player level points", CheckPlayerLevelPoints},
    {"player award points", CheckPlayerAwardPoints},
};

}  // namespace

std::span<const KindCheck> ChecksPlayer() {
  return kChecks;
}

}  // namespace detip::tests::misc

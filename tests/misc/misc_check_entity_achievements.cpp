// misc_check's kind checks of EntityAchievements (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_achievements_records.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckAchievementsTable(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::scenecontrol::entitySceneControlPinataAccessoryAchievementTable_s*>(data);
  c.Count("achievements", c.Size() / 20, r.achievements.size());
  for (size_t i = 0; i < r.achievements.size(); ++i) {
    for (uint32_t k = 0; k < 3; ++k) c.I32(i * 20 + k * 4, r.achievements[i].requirements[k], "requirements");
    c.U32(i * 20 + 12, r.achievements[i].sound, "sound");
    c.I32(i * 20 + 16, r.achievements[i].bonus, "bonus");
  }
}

constexpr KindCheck kChecks[] = {
    {"achievements table", CheckAchievementsTable},
};

}  // namespace

std::span<const KindCheck> ChecksEntityAchievements() {
  return kChecks;
}

}  // namespace detip::tests::misc

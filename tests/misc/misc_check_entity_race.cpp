// misc_check's kind check of the race's anim overrides (misc_check.h): the record against the pack's block, read at
// the offsets and widths the racers read it.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2_anim_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckRaceAnimOverrides(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::scenecontrol::competitionRace2AnimOverrides_s*>(data);
  for (uint32_t row = 0; row < entity::scenecontrol::kRaceAnimOverrideRows; ++row) {
    for (uint32_t i = 0; i < entity::scenecontrol::kRaceAnimSpeeds; ++i) c.F32((row * entity::scenecontrol::kRaceAnimSpeeds + i) * 4, r.rows[row].speeds[i], "speeds");
  }
}

constexpr KindCheck kChecks[] = {
    {"race anim overrides", CheckRaceAnimOverrides},
};

}  // namespace

std::span<const KindCheck> ChecksEntityRace() {
  return kChecks;
}

}  // namespace detip::tests::misc

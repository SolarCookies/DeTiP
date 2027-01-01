// misc_check's kind checks of UiPincam (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_pincam_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckRemoteCameraFightParams(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::entityPincamCameraTuning_s*>(data);
  const float values[] = {r.unknown_00, r.sideOnPitchLate, r.sideOnPitchEarly, r.overShoulderYawOffset, r.overShoulderDistance, r.overShoulderHeight};
  for (uint32_t i = 0; i < 6; ++i) c.F32(i * 4, values[i], "tuning");
  for (uint32_t i = 0; i < entity::kPincamFightShots; ++i) c.F32(0x18 + i * 4, r.fightShotEnds[i], "fightShotEnds");
}

constexpr KindCheck kChecks[] = {
    {"remote camera fight params", CheckRemoteCameraFightParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiPincam() {
  return kChecks;
}

}  // namespace detip::tests::misc

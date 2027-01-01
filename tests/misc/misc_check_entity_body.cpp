// misc_check's kind checks of EntityBody (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_body_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckHalo(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::entityBodyPinataHaloAsset_s*>(data);
  c.T(0, 128, r.fxAid, "fxAid");
  c.T(128, 128, r.cue, "cue");
  c.T(256, 128, r.starsAid, "starsAid");
}

void CheckMeterZones(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::entityBodyPinataMeterModeTable_s*>(data);
  c.Count("modes", c.Size() / 12, r.modes.size());
  for (size_t i = 0; i < r.modes.size(); ++i) {
    c.I32(i * 12, r.modes[i].min, "min");
    c.I32(i * 12 + 4, r.modes[i].max, "max");
    c.I32(i * 12 + 8, r.modes[i].holdsEvents, "holdsEvents");
  }
}

void CheckWildcardParams(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::entityBodyPinataWildcardParams_s*>(data);
  c.F32(0, r.sadEventTimeDivisor, "sadEventTimeDivisor");
  c.F32(4, r.valueBonus, "valueBonus");
}

constexpr KindCheck kChecks[] = {
    {"halo", CheckHalo},
    {"meter zones", CheckMeterZones},
    {"wildcard params", CheckWildcardParams},
};

}  // namespace

std::span<const KindCheck> ChecksEntityBody() {
  return kChecks;
}

}  // namespace detip::tests::misc

// misc_check's kind checks of SupportAvatar (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/support/support_pinata_avatar_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckAvatarSquash(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataAvatarSquashAsset_s*>(data);
  const auto core = [&](size_t at, const support::supportPinataAvatarSquashCore_s& value) {
    c.F32(at, value.scale, "core.scale");
    c.F32(at + 4, value.duration, "core.duration");
    c.F32(at + 8, value.unknown_08, "core.unknown_08");
  };
  for (uint32_t i = 0; i < support::kSquashIntoCorePoints; ++i) c.F32(i * 4, r.intoCorePoints[i], "intoCorePoints");
  core(0x10, r.intoCore);
  for (uint32_t i = 0; i < support::kSquashLoopCorePoints; ++i) c.F32(0x1C + i * 4, r.loopCorePoints[i], "loopCorePoints");
  core(0x20, r.loopCore);
  for (uint32_t i = 0; i < support::kSquashOutOfCorePoints; ++i) c.F32(0x2C + i * 4, r.outOfCorePoints[i], "outOfCorePoints");
  core(0x11C, r.outOfCore);
  c.T(0x128, 128, r.fxName, "fxName");
}

void CheckAvatarWobble(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataAvatarPosWobble_s*>(data);
  for (uint32_t i = 0; i < support::kWobblePointCount; ++i) c.F32(i * 4, r.points[i], "points");
  c.F32(0xA0, r.duration, "duration");
  c.F32(0xA4, r.scale, "scale");
  c.F32(0xA8, r.rise, "rise");
  c.F32(0xAC, r.wobbleTimer, "wobbleTimer");
  c.F32(0xB0, r.originalWp.x, "originalWp.x");
  c.F32(0xB4, r.originalWp.y, "originalWp.y");
  c.F32(0xB8, r.originalWp.z, "originalWp.z");
}

constexpr KindCheck kChecks[] = {
    {"avatar squash", CheckAvatarSquash},
    {"avatar wobble", CheckAvatarWobble},
};

}  // namespace

std::span<const KindCheck> ChecksSupportAvatar() {
  return kChecks;
}

}  // namespace detip::tests::misc

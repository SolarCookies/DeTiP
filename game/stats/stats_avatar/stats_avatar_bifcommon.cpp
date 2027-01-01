// stats_avatar_bifcommon, native: what the plants and trees share.

#include <bit>

#include "game/stats/stats.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr float kOtherCatalystScale = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1 (8215C720)

}  // namespace

// statsAvatarBifCommonGetCatalystScaleValue(stats, catalyst): how much a catalyst scales the plant: the stats' mature
// value for the first, 2, 3 and 4 for the others, 0.1 for anything else.
float statsAvatarBifCommonGetCatalystScaleValue(const statsAvatarBifCommon_s* stats, uint32_t catalyst) {
  switch (catalyst) {
    case 0:
      return stats->value.mature;
    case 1:
      return 2.0f;
    case 2:
      return 3.0f;
    case 3:
      return 4.0f;
    default:
      return kOtherCatalystScale;
  }
}
DETIP_NATIVE(sub_8254B7D0, statsAvatarBifCommonGetCatalystScaleValue);

}  // namespace detip::native::stats

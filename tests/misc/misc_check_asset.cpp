// misc_check's kind checks of Asset (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/asset/asset_misc_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckGardenGlobalEffects(Check& c, const void* data) {
  const auto& r = *static_cast<const asset::assetMiscFloats_s*>(data);
  c.Count("values", c.Size() / 4, r.values.size());
  for (size_t i = 0; i < r.values.size(); ++i) c.F32(i * 4, r.values[i], "values");
}

void CheckMeetResponses(Check& c, const void* data) {
  const auto& r = *static_cast<const asset::assetMiscWords_s*>(data);
  c.Count("values", c.Size() / 4, r.values.size());
  for (size_t i = 0; i < r.values.size(); ++i) c.U32(i * 4, r.values[i], "values");
}

void CheckAchievementsList(Check& c, const void* data) {
  const auto& r = *static_cast<const asset::assetMiscTexts_s*>(data);
  c.Count("names", c.Size() / 128, r.values.size());
  for (size_t i = 0; i < r.values.size(); ++i) c.T(i * 128, 128, r.values[i], "names");
}

constexpr KindCheck kChecks[] = {
    {"garden global effects", CheckGardenGlobalEffects},
    {"day curve", CheckGardenGlobalEffects},
    {"anger weights", CheckGardenGlobalEffects},
    {"taunt table", CheckGardenGlobalEffects},
    {"fight watered", CheckGardenGlobalEffects},
    {"alert subject line params", CheckGardenGlobalEffects},
    {"meet responses", CheckMeetResponses},
    {"meet investigate", CheckMeetResponses},
    {"experience bar", CheckMeetResponses},
    {"achievements list", CheckAchievementsList},
};

}  // namespace

std::span<const KindCheck> ChecksAsset() {
  return kChecks;
}

}  // namespace detip::tests::misc

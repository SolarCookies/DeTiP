// misc_check's kind checks of SupportFight (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/support/support_pinata_garden_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckFightGlobal(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataFightGlobal_s*>(data);
  for (uint32_t i = 0; i < support::kFightWinChances; ++i) c.F32(i * 4, r.winChances[i], "winChances");
  c.F32(0xA4, r.audienceRange, "audienceRange");
  c.F32(0xA8, r.loserDisappointChance, "loserDisappointChance");
  c.F32(0xB0, r.winnerFightChance, "winnerFightChance");
  c.F32(0xB8, r.swapRange, "swapRange");
  c.F32(0xBC, r.standApartScale, "standApartScale");
  c.F32(0xC0, r.standApartBase, "standApartBase");
  for (uint32_t i = 0; i < support::kFightSkillLevels; ++i) {
    c.I32(0xC8 + i * 12, r.levels[i].wins, "wins");
    c.I32(0xC8 + i * 12 + 4, r.levels[i].ability, "ability");
    c.U32(0xC8 + i * 12 + 8, r.levels[i].accessory, "accessory");
  }
}

constexpr KindCheck kChecks[] = {
    {"fight global", CheckFightGlobal},
};

}  // namespace

std::span<const KindCheck> ChecksSupportFight() {
  return kChecks;
}

}  // namespace detip::tests::misc

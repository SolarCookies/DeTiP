// misc_check's kind checks of Traps (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/traps_manager/traps_manager_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckTrapsParams(Check& c, const void* data) {
  const auto& r = *static_cast<const traps::trapsManagerParams_s*>(data);
  for (uint32_t i = 0; i < traps::kTrapsAllowanceCount; ++i) {
    c.I32(i * 8, r.allowance[i].level, "level");
    c.U32(i * 8 + 4, r.allowance[i].traps, "traps");
  }
  c.F32(0x28, r.scarabTimeOut, "scarabTimeOut");
  c.I32(0x2C, r.trapChance, "trapChance");
  c.T(0x30, 128, r.escapeTableAid, "escapeTableAid");
  c.F32(0xB0, r.expiryTimeMin, "expiryTimeMin");
  c.F32(0xB4, r.expiryTimeMax, "expiryTimeMax");
  c.I32(0xB8, r.expiryCatchChance, "expiryCatchChance");
  c.I32(0xBC, r.baitBonus, "baitBonus");
  c.T(0xC0, 128, r.autoTrapTableAid, "autoTrapTableAid");
}

constexpr KindCheck kChecks[] = {
    {"traps params", CheckTrapsParams},
};

}  // namespace

std::span<const KindCheck> ChecksTraps() {
  return kChecks;
}

}  // namespace detip::tests::misc

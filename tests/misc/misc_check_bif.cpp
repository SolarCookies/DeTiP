// misc_check's kind checks of Bif (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/bif/bif_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckPlantCatalysts(Check& c, const void* data) {
  const auto& r = *static_cast<const bif::bifCatalystItems_s*>(data);
  c.U32(0x0, r.catalystMask, "catalystMask");
}

constexpr KindCheck kChecks[] = {
    {"plant catalysts", CheckPlantCatalysts},
};

}  // namespace

std::span<const KindCheck> ChecksBif() {
  return kChecks;
}

}  // namespace detip::tests::misc

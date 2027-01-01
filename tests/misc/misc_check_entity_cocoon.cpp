// misc_check's kind checks of EntityCocoon (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_cocoon_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckCocoonScaleSpline(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::entityStatePinataCocoonScaleSpline_s*>(data);
  for (uint32_t i = 0; i < entity::kCocoonSplineKeys; ++i) {
    c.F32(i * 4, r.x[i], "x");
    c.F32(100 + i * 4, r.y[i], "y");
    c.F32(200 + i * 4, r.z[i], "z");
  }
}

constexpr KindCheck kChecks[] = {
    {"cocoon scale spline", CheckCocoonScaleSpline},
};

}  // namespace

std::span<const KindCheck> ChecksEntityCocoon() {
  return kChecks;
}

}  // namespace detip::tests::misc

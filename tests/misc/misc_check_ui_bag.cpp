// misc_check's kind checks of UiBag (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_bag_display_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckUiBagDisplayParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiBagDisplayUiParams_s*>(data);
  c.F32(0, r.errorHoldSeconds, "errorHoldSeconds");
}

constexpr KindCheck kChecks[] = {
    {"ui bag display params", CheckUiBagDisplayParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiBag() {
  return kChecks;
}

}  // namespace detip::tests::misc

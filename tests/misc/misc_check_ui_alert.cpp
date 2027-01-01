// misc_check's kind checks of UiAlert (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckUiAlertParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiAlertParams_s*>(data);
  c.F32(0, r.speed, "speed");
  c.F32(4, r.lifetime, "lifetime");
  c.F32(8, r.hiddenOpacity, "hiddenOpacity");
}

constexpr KindCheck kChecks[] = {
    {"ui alert params", CheckUiAlertParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiAlert() {
  return kChecks;
}

}  // namespace detip::tests::misc

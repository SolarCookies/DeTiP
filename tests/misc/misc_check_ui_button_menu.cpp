// misc_check's kind checks of UiButtonMenu (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckUiButtonMenuParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiButtonMenuParams_s*>(data);
  for (uint32_t i = 0; i < ui::kButtonMenuArts; ++i) {
    c.A(i * 32, r.art[i].buttonAid, "buttonAid");
    c.A(i * 32 + 8, r.art[i].leafAid, "leafAid");
    c.A(i * 32 + 16, r.art[i].flashAid, "flashAid");
    c.C(i * 32 + 24, r.art[i].colour, "colour");
  }
  c.F32(0x100, r.fadeTime, "fadeTime");
}

constexpr KindCheck kChecks[] = {
    {"ui button menu params", CheckUiButtonMenuParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiButtonMenu() {
  return kChecks;
}

}  // namespace detip::tests::misc

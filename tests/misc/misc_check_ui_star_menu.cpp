// misc_check's kind checks of UiStarMenu (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckStarMenuItems(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiStarMenuItems_s*>(data);
  for (uint32_t i = 0; i < ui::kStarMenuLeaves; ++i) {
    const ui::uiStarMenuItemRecord_s& item = r.records[i];
    const size_t at = i * 136;
    c.I32(at + 8, item.item, "item");
    c.A(at + 0x10, item.texture, "texture");
    c.T(at + 0x18, 32, item.label, "label");
    c.I32(at + 0x38, item.colour, "colour");
    c.A(at + 0x40, item.disabledTexture, "disabledTexture");
    c.T(at + 0x48, 32, item.disabledLabel, "disabledLabel");
    c.T(at + 0x68, 32, item.description, "description");
  }
  c.T(0x440, 128, r.locText, "locText");
  c.T(0x4C0, 32, r.topText, "topText");
}

constexpr KindCheck kChecks[] = {
    {"star menu items", CheckStarMenuItems},
};

}  // namespace

std::span<const KindCheck> ChecksUiStarMenu() {
  return kChecks;
}

}  // namespace detip::tests::misc

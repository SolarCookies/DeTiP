// misc_check's kind checks of UiPartyMap (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckUiPhotosSlideshowParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiPhotosSlideshowResource_s*>(data);
  c.A(0, r.defaultAid, "defaultAid");
  c.A(8, r.unusedAid, "unusedAid");
  for (uint32_t i = 0; i < 6; ++i) c.A(16 + i * 8, r.aids[i], "aids");
  for (uint32_t i = 0; i < 4; ++i) c.A(64 + i * 8, r.pipAids[i], "pipAids");
  c.F32(96, r.stepInterval, "stepInterval");
}

void CheckUiUploadVisionCardMenuParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiPhotosUploadVisionCardMenuParams_s*>(data);
  c.A(0, r.giftConfirm, "giftConfirm");
  c.A(8, r.shareConfirm, "shareConfirm");
  c.A(16, r.notEnoughMoney, "notEnoughMoney");
}

constexpr KindCheck kChecks[] = {
    {"ui photos slideshow params", CheckUiPhotosSlideshowParams},
    {"ui upload vision card menu params", CheckUiUploadVisionCardMenuParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiPartyMap() {
  return kChecks;
}

}  // namespace detip::tests::misc

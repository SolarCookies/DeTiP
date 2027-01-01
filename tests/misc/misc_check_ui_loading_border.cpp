// misc_check's kind checks of UiLoadingBorder (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckLoadingBorderParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiLoadingBorderStaticParams_s*>(data);
  c.F32(0, r.tipSeconds, "tipSeconds");
  c.U32(4, r.tipGap, "tipGap");
}

constexpr KindCheck kChecks[] = {
    {"loading border params", CheckLoadingBorderParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiLoadingBorder() {
  return kChecks;
}

}  // namespace detip::tests::misc

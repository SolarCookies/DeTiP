// misc_check's kind checks of UiHowTo (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckHowToPages(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiJournalHowToPages_s*>(data);
  for (uint32_t i = 0; i < ui::kHowToPageCount; ++i) {
    c.T(i * 160, 128, r.pages[i].locText, "locText");
    c.T(i * 160 + 128, 32, r.pages[i].picture, "picture");
  }
}

constexpr KindCheck kChecks[] = {
    {"how to pages", CheckHowToPages},
};

}  // namespace

std::span<const KindCheck> ChecksUiHowTo() {
  return kChecks;
}

}  // namespace detip::tests::misc

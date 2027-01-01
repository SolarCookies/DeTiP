// misc_check's kind checks of UiBubble (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckSpeechBubbleParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiXuiSpeechBubbleParams_s*>(data);
  c.F32(0, r.startShowTimeSecs, "startShowTimeSecs");
  c.F32(4, r.endShowTimeSecs, "endShowTimeSecs");
  c.F32(8, r.slowScrollSpeed, "slowScrollSpeed");
  c.F32(12, r.fastScrollSpeed, "fastScrollSpeed");
}

void CheckSplashScreenParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiSplashScreenParams_s*>(data);
  for (uint32_t i = 0; i < 7; ++i) c.A(i * 8, r.pictures[i], "pictures");
}

constexpr KindCheck kChecks[] = {
    {"speech bubble params", CheckSpeechBubbleParams},
    {"ui splash screen params", CheckSplashScreenParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiBubble() {
  return kChecks;
}

}  // namespace detip::tests::misc

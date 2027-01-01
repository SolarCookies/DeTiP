// misc_check's kind checks of CursorCamera (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/cursor/cursor_tool/cursor_tool_bag_ida.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckCursorToolCamera(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorToolCameraParamsRecord_s*>(data);
  c.I32(0, r.skin, "skin");
  c.F32(4, r.fov, "fov");
  c.F32(8, r.farDist, "farDist");
  c.T(0xC, 128, r.shutterCue, "shutterCue");
  c.T(0x8C, 128, r.zoomCue, "zoomCue");
  c.U32(0x10C, r.statNeeded, "statNeeded");
  c.U32(0x114, r.statChance, "statChance");
  c.A(0x118, r.pipTextFull, "pipTextFull");
  c.A(0x120, r.pipTextNoDevice, "pipTextNoDevice");
}

constexpr KindCheck kChecks[] = {
    {"cursor tool camera", CheckCursorToolCamera},
};

}  // namespace

std::span<const KindCheck> ChecksCursorCamera() {
  return kChecks;
}

}  // namespace detip::tests::misc

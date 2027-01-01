// misc_check's kind checks of UiFrontend (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_frontend_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckAttractSequenceParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiAttractSequenceParams_s*>(data);
  c.U32(0, r.unknown_00, "unknown_00");
  c.F32(4, r.idleTime, "idleTime");
  c.F32(8, r.attractLength, "attractLength");
}

constexpr KindCheck kChecks[] = {
    {"attract sequence params", CheckAttractSequenceParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiFrontend() {
  return kChecks;
}

}  // namespace detip::tests::misc

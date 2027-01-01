// misc_check's kind checks of UiAvatar (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_game_avatar_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckUiAvatarParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiGameAvatarParams_s*>(data);
  c.F32(0, r.renameCheer, "renameCheer");
}

constexpr KindCheck kChecks[] = {
    {"ui avatar params", CheckUiAvatarParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiAvatar() {
  return kChecks;
}

}  // namespace detip::tests::misc

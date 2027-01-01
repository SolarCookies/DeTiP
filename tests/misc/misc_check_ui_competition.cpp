// misc_check's kind checks of UiCompetition (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_params_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckUiAvatarFinderParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiAvatarFinderParams_s*>(data);
  c.F32(0, r.closeDelay, "closeDelay");
  c.T(4, 128, r.markerArt, "markerArt");
}

void CheckUiJudgeSelectionParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiJudgeSelectionParams_s*>(data);
  c.F32(544, r.finishDelay, "finishDelay");
  c.F32(548, r.pickTime, "pickTime");
  c.F32(552, r.pickTime2, "pickTime2");
  c.A(560, r.takenImage, "takenImage");
  c.A(568, r.defaultImage, "defaultImage");
}

void CheckUiCompetitionLobbyParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiCompetitionLobbyData_s*>(data);
  c.F32(0, r.wheelSeconds, "wheelSeconds");
  for (uint32_t i = 0; i < ui::kCompetitionLobbyTypes; ++i) {
    c.U32(8 + 12 * i, r.types[i].hasTweak, "types.hasTweak");
    c.U32(12 + 12 * i, r.types[i].tweakLowest, "types.tweakLowest");
    c.U32(16 + 12 * i, r.types[i].tweakHighest, "types.tweakHighest");
  }
  for (uint32_t i = 0; i < ui::kLobbyImageCount; ++i) {
    c.A(32 + 8 * i, r.images[i], "images");
  }
  c.T(112, 128, r.locText, "locText");
  for (uint32_t i = 0; i < ui::kCompetitionLobbyPlaces; ++i) {
    c.F32(368 + 4 * i, r.placePoints[i], "placePoints");
  }
  for (uint32_t i = 0; i < ui::kCompetitionLobbyHolders; ++i) {
    c.A(384 + 16 * i, r.holders[i].image, "holders.image");
    c.U32(392 + 16 * i, r.holders[i].rgba, "holders.rgba");
    c.F32(396 + 16 * i, r.holders[i].strokeWidth, "holders.strokeWidth");
  }
  for (uint32_t i = 0; i < ui::kCompetitionLobbyJudges; ++i) {
    c.T(448 + 136 * i, 128, r.judges[i].textAid, "judges.textAid");
    c.A(576 + 136 * i, r.judges[i].tagGroupAid, "judges.tagGroupAid");
  }
  const ui::uiCompetitionRandomConfig_s& random = r.randomConfig;
  c.F32(6840, random.valueLow, "randomConfig.valueLow");
  c.F32(6844, random.valueHigh, "randomConfig.valueHigh");
  for (uint32_t i = 0; i < ui::kCompetitionAccessorySlots; ++i) {
    c.F32(6848 + 4 * i, random.accessoryNoneChance[i], "randomConfig.accessoryNoneChance");
  }
  c.F32(6904, random.variantNoneChance, "randomConfig.variantNoneChance");
  for (uint32_t i = 0; i < 4; ++i) {
    c.I32(6908 + 8 * i, random.ranges[i][0], "randomConfig.ranges.low");
    c.I32(6912 + 8 * i, random.ranges[i][1], "randomConfig.ranges.high");
  }
}

constexpr KindCheck kChecks[] = {
    {"ui avatar finder params", CheckUiAvatarFinderParams},
    {"ui judge selection params", CheckUiJudgeSelectionParams},
    {"ui competition lobby params", CheckUiCompetitionLobbyParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiCompetition() {
  return kChecks;
}

}  // namespace detip::tests::misc

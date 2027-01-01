// misc_check's kind checks of UiShop (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_game/ui_game_shop_types.h"
#include "game/ui/ui_system_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckShopPricing(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiGameShopPricing_s*>(data);
  const float* values[] = {&r.noChange, &r.noSale, &r.saleMin, &r.saleMax, &r.variance, &r.sellBack};
  for (uint32_t i = 0; i < 6; ++i) c.F32(i * 4, *values[i], "pricing");
}

void CheckShopCalloutCost(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiGameShopCalloutParams_s*>(data);
  for (uint32_t i = 0; i < ui::kShopLevels; ++i) c.I32(i * 4, r.percentByLevel[i], "percentByLevel");
}

void CheckShopHunterParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiGameShopHunterParams_s*>(data);
  c.T(0, 128, r.iconName, "iconName");
  for (uint32_t s = 0; s < ui::kHunterServices; ++s) {
    const size_t at = 0x80 + s * 508;
    c.T(at, 128, r.services[s].iconName, "services.iconName");
    c.T(at + 0x80, 128, r.services[s].locAid, "services.locAid");
    c.T(at + 0x100, 32, r.services[s].name, "services.name");
    for (uint32_t l = 0; l < ui::kShopLevels; ++l) {
      const ui::uiGameShopHunterLevel_s& level = r.services[s].levels[l];
      const int32_t values[] = {level.price, level.shortestDays, level.shortestHours, level.longestDays, level.longestHours};
      for (uint32_t v = 0; v < 5; ++v) c.I32(at + 0x120 + l * 20 + v * 4, values[v], "services.levels");
    }
  }
}

void CheckShopPetShopParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiGameShopPetShopParams_s*>(data);
  for (uint32_t i = 0; i < ui::kPetShopClassIcons; ++i) c.T(i * 128, 128, r.classIconNames[i], "classIconNames");
  for (uint32_t i = 0; i < ui::kPetShopColourIcons; ++i) c.T(0x680 + i * 128, 128, r.colourIconNames[i], "colourIconNames");
}

void CheckShopTinkerParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiGameShopTinkerParams_s*>(data);
  for (uint32_t i = 0; i < ui::kTinkerTickets; ++i) {
    const size_t at = i * 440;
    c.I32(at, r.tickets[i].percentage, "percentage");
    c.T(at + 4, 128, r.tickets[i].statsName, "statsName");
    c.T(at + 0x84, 128, r.tickets[i].locAid, "locAid");
    c.T(at + 0x104, 128, r.tickets[i].appearance, "appearance");
    c.T(at + 0x184, 32, r.tickets[i].name, "name");
  }
}

void CheckUiSystemParams(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::uiSystemParams_s*>(data);
  c.T(0, 128, r.introCue, "introCue");
  c.T(0x80, 128, r.lineCue, "lineCue");
  c.F32(0x100, r.volume, "volume");
  c.F32(0x104, r.interval, "interval");
  c.F32(0x108, r.param2, "param2");
  for (uint32_t i = 0; i < ui::kPressEffectKeys; ++i) c.F32(0x10C + i * 4, r.pressEffectOpacityKeys[i], "pressEffectOpacityKeys");
  for (uint32_t i = 0; i < ui::kPressEffectKeys; ++i) c.F32(0x134 + i * 4, r.pressEffectScaleKeys[i], "pressEffectScaleKeys");
  c.A(0x160, r.assetA, "assetA");
  c.A(0x168, r.assetB, "assetB");
}

constexpr KindCheck kChecks[] = {
    {"shop pricing", CheckShopPricing},
    {"shop callout cost", CheckShopCalloutCost},
    {"shop hunter params", CheckShopHunterParams},
    {"shop pet shop params", CheckShopPetShopParams},
    {"shop tinker params", CheckShopTinkerParams},
    {"ui system params", CheckUiSystemParams},
};

}  // namespace

std::span<const KindCheck> ChecksUiShop() {
  return kChecks;
}

}  // namespace detip::tests::misc

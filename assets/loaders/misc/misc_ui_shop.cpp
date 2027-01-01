// The misc loader's kinds of the shops' tables and the ui system (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_game/ui_game_shop_types.h"
#include "game/ui/ui_system_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool ShopPricing(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiGameShopPricing_s pricing{};
  fields.Read("noChange", pricing.noChange);
  fields.Read("noSale", pricing.noSale);
  fields.Read("saleMin", pricing.saleMin);
  fields.Read("saleMax", pricing.saleMax);
  fields.Read("variance", pricing.variance);
  fields.Read("sellBack", pricing.sellBack);
  return fields.Give(std::move(pricing), sizeof(pricing), out, problem);
}

bool ShopCalloutCost(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiGameShopCalloutParams_s table{};
  fields.Read("percentByLevel", table.percentByLevel);
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool ShopHunterParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiGameShopHunterParams_s table{};
  fields.Text("iconName", table.iconName);
  for (uint32_t s = 0; s < ui::kHunterServices; ++s) {
    ui::uiGameShopHunterService_s& service = table.services[s];
    fields.Text(Fields::Item("services", s, "iconName"), service.iconName);
    fields.Text(Fields::Item("services", s, "locAid"), service.locAid);
    fields.Text(Fields::Item("services", s, "name"), service.name);
    const std::string levels = std::format("services[{}].levels", s);
    for (uint32_t l = 0; l < ui::kShopLevels; ++l) {
      ui::uiGameShopHunterLevel_s& level = service.levels[l];
      fields.Read(Fields::Item(levels, l, "price"), level.price);
      fields.Read(Fields::Item(levels, l, "shortestDays"), level.shortestDays);
      fields.Read(Fields::Item(levels, l, "shortestHours"), level.shortestHours);
      fields.Read(Fields::Item(levels, l, "longestDays"), level.longestDays);
      fields.Read(Fields::Item(levels, l, "longestHours"), level.longestHours);
    }
  }
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool ShopPetShopParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiGameShopPetShopParams_s table{};
  for (uint32_t i = 0; i < ui::kPetShopClassIcons; ++i) {
    fields.Text(Fields::Item("classIcons", i, "name"), table.classIconNames[i]);
  }
  for (uint32_t i = 0; i < ui::kPetShopColourIcons; ++i) {
    fields.Text(Fields::Item("colourIcons", i, "name"), table.colourIconNames[i]);
  }
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool ShopTinkerParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiGameShopTinkerParams_s table{};
  for (uint32_t i = 0; i < ui::kTinkerTickets; ++i) {
    ui::uiGameShopTinkerTicket_s& ticket = table.tickets[i];
    fields.Read(Fields::Item("tickets", i, "percentage"), ticket.percentage);
    fields.Text(Fields::Item("tickets", i, "statsName"), ticket.statsName);
    fields.Text(Fields::Item("tickets", i, "locAid"), ticket.locAid);
    fields.Text(Fields::Item("tickets", i, "appearance"), ticket.appearance);
    fields.Text(Fields::Item("tickets", i, "name"), ticket.name);
  }
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool SystemParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiSystemParams_s params{};
  fields.Read("introCue", params.introCue);
  fields.Read("lineCue", params.lineCue);
  fields.Read("volume", params.volume);
  fields.Read("interval", params.interval);
  fields.Read("param2", params.param2);
  fields.Read("pressEffectOpacityKeys", params.pressEffectOpacityKeys);
  fields.Read("pressEffectScaleKeys", params.pressEffectScaleKeys);
  fields.Aid("assetA", params.assetA);
  fields.Aid("assetB", params.assetB);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"shop pricing", ShopPricing},
    {"shop callout cost", ShopCalloutCost},
    {"shop hunter params", ShopHunterParams},
    {"shop pet shop params", ShopPetShopParams},
    {"shop tinker params", ShopTinkerParams},
    {"ui system params", SystemParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiShop() {
  return kKinds;
}

}  // namespace detip::native::assets::misc

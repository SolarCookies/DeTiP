#include "game/modding/items/item_asset.h"

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <utility>

#include "game/modding/models/models.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/things/thing_record.h"
#include "game/tags/home_sites.h"
#include "game/tags/tags.h"

namespace detip::native::modding::items {

namespace {

using json = nlohmann::json;
using things::FieldOf;
using things::Lines;
using things::TextOf;

constexpr const char* kTextsStruct = "TiP/ItemTexts";
constexpr std::string_view kAvatarKind = "avatar_";
constexpr things::ThingKind kItem{.word = "item", .find = GameItemOf};

// The classes whose things need no base (docs/native_fabric_items.md 3): what the game does with one of them has been gone
// through for a tag of a mod. Any other class needs a base, whose place in the game's tables its things take.
constexpr std::array<std::string_view, 4> kOwnClasses = {"avatar_fruit", "avatar_home", "avatar_sweet", "avatar_zztoy"};

constexpr std::array kValueFields = {things::kPriceField, things::kBuyRateField, things::kLevelField};

constexpr int64_t kMostCost = 1000000;
constexpr things::ValueField kShopLevelField{.name = "level", .most = things::kMostLevel};
constexpr things::ValueField kShopPriceField{.name = "price", .least = 1, .most = things::kMostCoins};
constexpr things::ValueField kItemCostField{.name = "cost", .most = kMostCost};
constexpr things::ValueField kMemoryField{.name = "memory", .most = kMostCost};
constexpr things::ValueField kDrawingField{.name = "drawing", .most = kMostCost};
constexpr std::array kShopFields = {kShopLevelField, kShopPriceField};
constexpr std::array kBudgetFields = {kItemCostField, kMemoryField, kDrawingField};

// The class an item's tag names, null for a tag that names none an item can be of.
const things::ThingClass* ItemClassOf(const json& asset) {
  const things::ThingClass* const found = things::ClassOfTagName(TextOf(asset, "tag"));
  return found != nullptr && found->part != nullptr && found->kind.starts_with(kAvatarKind) ? found : nullptr;
}

// A home is what a building site becomes, so the two are made of one file (home_site.h), and its door, its beds and the place
// the site leaves for it are its body's.
void CheckHome(const json& asset, const things::ThingClass& thingClass, Lines& problems) {
  if (thingClass.tagPrefix == tags::kSitePrefix) {
    problems.push_back(std::format("tag \"{}\": the site of a home is made with the home. Make a {}", TextOf(asset, "tag"), tags::kHomePrefix));
  } else if (IsHome(thingClass.tagClass) && models::IsModelPath(TextOf(asset, "model"))) {
    problems.push_back("model: a home can't have a Model asset yet, only the body of one of the game's");
  }
}

// What a shop asks is the price times the buy rate, so a file that says what is asked can't give the rate or a price of 0.
void CheckShopPrice(const json& asset, Lines& problems) {
  const json& value = FieldOf(asset, "value");
  if (FieldOf(FieldOf(asset, "shop"), kShopPriceField.name).is_null()) {
    return;
  }
  if (!FieldOf(value, things::kBuyRateField.name).is_null()) {
    problems.push_back("shop \"price\" and value \"buy_rate\" both say what a shop asks: leave one out");
  }
  if (FieldOf(value, things::kPriceField.name) == 0) {
    problems.push_back("shop \"price\": a shop can't ask for what is worth nothing, value \"price\" is 0");
  }
}

Lines CheckItem(const std::string& text) {
  const json asset = json::parse(text, nullptr, false);
  Lines problems;
  const std::string tag = TextOf(asset, "tag");
  const things::ThingClass* const thingClass = ItemClassOf(asset);
  if (thingClass == nullptr || !things::IsTagName(tag, thingClass->tagPrefix)) {
    problems.push_back(std::format("tag \"{}\": an item is named after its class (Fruit_, ZZToy_ and the like) and 1 to {} letters and digits, such as Fruit_glowberry", tag, things::kLongestName));
  }
  if (thingClass == nullptr) {
    return problems;
  }
  if (TextOf(asset, "base").empty() && std::ranges::find(kOwnClasses, thingClass->kind) == kOwnClasses.end()) {
    problems.push_back(std::format("it has no \"base\": a {} needs one of the game's to start from, only a fruit, a home, a sweet or a toy does not", thingClass->word));
  }
  CheckHome(asset, *thingClass, problems);
  things::CheckBase(asset, *thingClass, kItem, problems);
  things::CheckValues(asset, "value", kValueFields, problems);
  things::CheckSize(asset, problems);
  things::CheckValues(asset, "shop", kShopFields, problems);
  CheckShopPrice(asset, problems);
  things::CheckValues(asset, "budget", kBudgetFields, problems);
  things::CheckGroups(asset, problems);
  things::CheckStats(asset, *thingClass, problems);
  return problems;
}

Lines WarnItem(const std::string& text) {
  const json asset = json::parse(text, nullptr, false);
  Lines warnings;
  things::WarnOfNames(asset, warnings);
  things::WarnOfIcon(asset, warnings);
  const things::ThingClass* const thingClass = ItemClassOf(asset);
  if (thingClass != nullptr && IsHome(thingClass->tagClass) && FieldOf(asset, "shop").is_null()) {
    warnings.push_back("it has no \"shop\": Willy Builder does not sell it, so no garden can have it");
  }
  if (thingClass == nullptr || !TextOf(asset, "base").empty()) {
    return warnings;
  }
  if (FieldOf(FieldOf(asset, "value"), things::kPriceField.name).is_null()) {
    warnings.push_back(std::format("value \"price\" is not there, and it has no \"base\" to have one from: it costs what the middle {} of the game does", thingClass->word));
  }
  if (TextOf(FieldOf(asset, "texts"), "info").empty()) {
    warnings.push_back("it has no \"info\" in its \"texts\", and no \"base\" to have it from: its page of the journal says nothing of it");
  }
  return warnings;
}

std::optional<uint32_t> CostOf(const json& costs, const things::ValueField& field) {
  const json& cost = FieldOf(costs, field.name);
  return cost.is_null() ? std::nullopt : std::optional(cost.get<uint32_t>());
}

}  // namespace

bool IsHome(int32_t tagClass) {
  return things::ClassOf(tagClass).tagPrefix == tags::kHomePrefix;
}

int32_t GameItemOf(const things::ThingClass& thingClass, std::string_view field, std::string_view name, std::string* why) {
  const int32_t found = things::GameTagNamed(thingClass.tagClass, name);
  if (found != tags::kNoTag && things::HasRecord(found)) {
    return found;
  }
  if (things::IsModsName(name)) {
    *why = std::format("{} \"{}\" is a mod's: an item has to start from the game's", field, name);
  } else if (found != tags::kNoTag) {
    *why = std::format("{} \"{}\" can't be used: the game has its name but no such {}", field, name, thingClass.word);
  } else {
    *why = std::format("{} \"{}\" is no {} of the game{}", field, name, thingClass.word, things::DidYouMean(things::WithoutPrefix(name, thingClass.tagPrefix), things::GameNamesOf(thingClass.tagClass)));
  }
  return tags::kNoTag;
}

Item ReadItem(const fabric::content::GameAsset& asset) {
  const json file = json::parse(asset.json, nullptr, false);
  Item item;
  things::ReadThing(asset, file, *ItemClassOf(file), kItem, item);
  if (const json& shop = FieldOf(file, "shop"); shop.is_object()) {
    const json& level = FieldOf(shop, kShopLevelField.name);
    item.shopLevel = level.is_null() ? 0 : level.get<int64_t>();
    if (const json& price = FieldOf(shop, kShopPriceField.name); !price.is_null()) {
      item.shopPrice = price.get<int64_t>();
    }
  }
  const json& costs = FieldOf(file, "budget");
  item.costs = {.item = CostOf(costs, kItemCostField), .memory = CostOf(costs, kMemoryField), .drawing = CostOf(costs, kDrawingField)};
  return item;
}

void DeclareItems() {
  fabric::content::DeclareStruct({
      .path = kTextsStruct,
      .help = "What the game says of an item. One left empty is what it says of the base, or nothing without one",
      .fields = {
          things::WordsField("name", "Its name"),
          things::WordsField("info", "The journal's words about it"),
      },
  });
  fabric::content::DeclareAssetType({
      .path = std::string(kItemType),
      .kind = "item",
      .label = "Item",
      .help = "A new thing of the game: a fruit, a toy, a home. Whatever it leaves out is as its base has it, or without one as most of the game's own of its class have it",
      .fields = {
          things::TextField("tag", {}, "Tag", "Its name in the game: its class (Fruit_, ZZToy_, Home_ and the like) and 1 to 20 letters and digits. Saves keep it, so never change it"),
          things::TextField("base", "TiP/Tags", "Base", "The game's item of the same class it starts from, which has what this leaves out. A fruit, a home or a toy needs none"),
          things::TextField("model", "TiP/Tags", "Model", "The game's item of the same class whose body it has (model, animations and size), or a Model asset of the mod's. The base's when empty"),
          things::StructField("texts", kTextsStruct, "Texts", "What the game says of it"),
          things::IconField(),
          things::FreeField("value", "Value", "What it is worth: price, buy_rate and level"),
          things::SizeField(),
          things::TexturesField(),
          things::FreeField("shop", "Shop", "That the shops of its class sell it, and from which level of the player, and what they ask when that is not its price times its buy_rate: {\"level\": 5, \"price\": 160}. No shop does when it is not there"),
          things::FreeField("budget", "Budget", "What one takes of the garden's space: cost, memory and drawing"),
          things::GroupsField(),
          things::StatsField(),
      },
      .check = CheckItem,
      .warn = WarnItem,
  });
}

}  // namespace detip::native::modding::items

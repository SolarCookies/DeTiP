#include "game/modding/pinatas/pinata_asset.h"

#include <algorithm>
#include <format>
#include <string>
#include <utility>

#include "game/modding/models/models.h"
#include "game/modding/pinatas/pinata_names.h"
#include "game/modding/pinatas/pinata_requirements.h"
#include "game/modding/things/thing_names.h"

namespace detip::native::modding::pinatas {

namespace {

using json = nlohmann::json;
using things::FieldOf;
using things::Lines;
using things::TextOf;

constexpr int64_t kMostSweets = 100;
constexpr const char* kTextsStruct = "TiP/PinataTexts";
constexpr things::ThingKind kSpecies{.word = "species", .find = GameSpeciesOf};

constexpr things::ValueField kSweetsField{.name = "sweets", .most = kMostSweets};
constexpr things::ValueField kVariantPriceField{.name = "variant_price", .most = things::kMostCoins, .count = 3};
constexpr std::array kValueFields = {things::kPriceField, things::kBuyRateField, things::kLevelField, kSweetsField, kVariantPriceField};

struct RegionName {
  std::string_view name;
  tags::Region region;
};
constexpr std::array kRegions = {RegionName{"Main", tags::Region::kMain}, RegionName{"Pinarctic", tags::Region::kPinarctic}, RegionName{"DessertDesert", tags::Region::kDessertDesert}};

// The lists of a diet and the requirement each is.
struct DietList {
  std::string_view name;
  std::string_view requirement;
};
constexpr std::array kDietLists = {DietList{"eats", "Eat"}, DietList{"loves", "LovesFood"}, DietList{"likes", "LikesFood"}, DietList{"dislikes", "DislikesFood"}, DietList{"hates", "HatesFood"}};

// The requirements a species without a base should say, with what it means in the game when it does not.
struct Unsaid {
  std::string_view requirement;
  std::string_view meaning;
};
constexpr std::array kUnsaid = {Unsaid{"Appear", "it can appear at any time"}, Unsaid{"Visit", "it visits any garden"}, Unsaid{"Resident", "it moves into any garden"}, Unsaid{"Romance", "it romances when its home is in the garden and there is room"}, Unsaid{"Eat", "it eats nothing"}};

// The checks of one file alone. What a file names of other assets and mods is looked up when the species is made.

const things::ThingClass& Animals() {
  return things::ClassOf(things::kClassAnimal);
}

void CheckTag(const json& asset, Lines& problems) {
  if (const std::string tag = TextOf(asset, "tag"); !things::IsTagName(tag, Animals().tagPrefix)) {
    problems.push_back(std::format("tag \"{}\": a species is named {} and 1 to {} letters and digits, such as Animal_glowworm", tag, Animals().tagPrefix, things::kLongestName));
  }
}

void CheckRequirements(const json& asset, Lines& problems) {
  if (!things::HasObject(asset, "requirements", problems)) {
    return;
  }
  for (const auto& [name, steps] : FieldOf(asset, "requirements").items()) {
    if (RequirementNamed(name) < 0) {
      problems.push_back(std::format("requirements \"{}\" is no requirement of a pinata{}", name, things::DidYouMean(name, RequirementNames())));
    } else if (!steps.is_string()) {
      for (const std::string& problem : StepProblems(steps)) {
        problems.push_back(std::format("requirements \"{}\": {}", name, problem));
      }
    }
  }
}

void CheckDiet(const json& asset, Lines& problems) {
  if (!things::HasObject(asset, "diet", problems)) {
    return;
  }
  const json& requirements = FieldOf(asset, "requirements");
  for (const auto& [name, foods] : FieldOf(asset, "diet").items()) {
    const auto list = std::ranges::find(kDietLists, name, &DietList::name);
    if (list == kDietLists.end()) {
      problems.push_back(std::format("diet \"{}\" is no part of a diet: eats, loves, likes, dislikes or hates", name));
    } else if (!things::IsListOfNames(foods) || foods.empty()) {
      problems.push_back(std::format("diet \"{}\" is not a list of tags and tag groups", name));
    } else if (requirements.is_object() && requirements.contains(list->requirement)) {
      problems.push_back(std::format("diet \"{}\" and requirements \"{}\" say the same thing twice", name, list->requirement));
    }
  }
}

void CheckRegion(const json& asset, Lines& problems) {
  const std::string region = TextOf(asset, "region");
  if (!region.empty() && std::ranges::find(kRegions, region, &RegionName::name) == kRegions.end()) {
    problems.push_back(std::format("region \"{}\" is none: Main, Pinarctic or DessertDesert", region));
  }
}

Lines CheckPinata(const std::string& text) {
  const json asset = json::parse(text, nullptr, false);
  Lines problems;
  CheckTag(asset, problems);
  things::CheckBase(asset, Animals(), kSpecies, problems);
  things::CheckValues(asset, "value", kValueFields, problems);
  things::CheckSize(asset, problems);
  CheckRequirements(asset, problems);
  CheckDiet(asset, problems);
  CheckRegion(asset, problems);
  things::CheckGroups(asset, problems);
  things::CheckStats(asset, Animals(), problems);
  return problems;
}

Lines WarnPinata(const std::string& text) {
  const json asset = json::parse(text, nullptr, false);
  Lines warnings;
  things::WarnOfNames(asset, warnings);
  // One with a model of its own is shown by a picture drawn of that model (models/models.h).
  if (!models::IsModelPath(TextOf(asset, "model"))) {
    things::WarnOfIcon(asset, warnings);
  }
  if (!TextOf(asset, "base").empty()) {
    return warnings;
  }
  const json& requirements = FieldOf(asset, "requirements");
  const json& diet = FieldOf(asset, "diet");
  for (const Unsaid& unsaid : kUnsaid) {
    const auto list = std::ranges::find(kDietLists, unsaid.requirement, &DietList::requirement);
    const bool said = (requirements.is_object() && requirements.contains(unsaid.requirement)) || (list != kDietLists.end() && diet.is_object() && diet.contains(list->name));
    if (!said) {
      warnings.push_back(std::format("requirements \"{}\" is not there, and it has no \"base\" to have one from: {}", unsaid.requirement, unsaid.meaning));
    }
  }
  return warnings;
}

}  // namespace

Pinata ReadPinata(const fabric::content::GameAsset& asset) {
  const json file = json::parse(asset.json, nullptr, false);
  Pinata pinata;
  things::ReadThing(asset, file, Animals(), kSpecies, pinata);
  const json& value = FieldOf(file, "value");
  if (const json& sweets = FieldOf(value, kSweetsField.name); !sweets.is_null()) {
    pinata.sweets = sweets.get<int64_t>();
  }
  if (const json& prices = FieldOf(value, kVariantPriceField.name); !prices.is_null()) {
    pinata.variantPrice = prices.get<std::array<int64_t, 3>>();
  }
  for (const auto& [name, steps] : FieldOf(file, "requirements").items()) {
    pinata.requirements[RequirementNamed(name)] = steps;
  }
  for (const auto& [name, foods] : FieldOf(file, "diet").items()) {
    pinata.diet[RequirementNamed(std::ranges::find(kDietLists, name, &DietList::name)->requirement)] = foods;
  }
  if (const auto region = std::ranges::find(kRegions, TextOf(file, "region"), &RegionName::name); region != kRegions.end()) {
    pinata.region = region->region;
  }
  pinata.home = TextOf(file, "home");
  pinata.egg = TextOf(file, "egg");
  pinata.maze = TextOf(file, "romance_maze");
  return pinata;
}

void DeclarePinatas() {
  fabric::content::DeclareStruct({
      .path = kTextsStruct,
      .help = "What the game says of a species. One left empty is what it says of the base, or nothing without one",
      .fields = {
          things::WordsField("name", "Its name"),
          things::WordsField("info", "The journal's words about it"),
          things::WordsField("enter", "The journal's words once it has visited"),
          things::WordsField("resident", "The journal's words once it has moved in"),
          things::WordsField("mate", "The journal's words once it has romanced"),
          things::WordsField("eat", "The journal's words about what it eats"),
      },
  });
  fabric::content::DeclareAssetType({
      .path = std::string(kPinataType),
      .kind = "pinata",
      .label = "Pinata",
      .help = "A new species of pinata. Whatever it leaves out is as its base has it, or without one as most of the game's pinatas have it",
      .fields = {
          things::TextField("tag", {}, "Tag", "Its name in the game, Animal_ and 1 to 20 letters and digits. Saves keep it, so never change it"),
          things::TextField("base", "TiP/Pinatas", "Base", "The game's species it starts from, which has what this leaves out. It can be empty"),
          things::TextField("model", "TiP/Pinatas", "Model", "The game's species whose body it has (model, animations, size and movement), or a Model asset of the mod's. The base's when empty"),
          things::StructField("texts", kTextsStruct, "Texts", "What the game says of it"),
          things::IconField(),
          things::FreeField("value", "Value", "What it is worth: price, buy_rate, level, sweets and the three of variant_price"),
          things::SizeField(),
          things::TexturesField(),
          things::FreeField("requirements", "Requirements", "What it needs to appear, visit and the rest: steps for each, or the path of a Requirement asset"),
          things::FreeField("diet", "Diet", "What it eats, loves, likes, dislikes and hates: lists of tags and tag groups"),
          things::TextField("home", "TiP/Tags", "Home", "Where it sleeps and romances: a home of the game's or a mod's (Home_worm, lamp:Home_lamp), or a species whose home it shares. The base's when empty, or without a base that of the species whose body it has"),
          things::TextField("egg", "TiP/Pinatas", "Egg", "Whose egg it hatches from, a species or an egg of the game's (worm, Egg_worm), or a Texture asset for an egg with a pattern of its own. The base's when empty, or one in the colours of its Model asset"),
          things::TextField("romance_maze", "TiP/Pinatas", "Romance maze", "The maze of its romances: that of a species of the game (worm), or a Romance Maze asset. The base's when empty, or without a base that of the species whose body it has"),
          things::TextField("region", {}, "Region", "Where it comes from: Main, Pinarctic or DessertDesert"),
          things::GroupsField(),
          things::StatsField(),
      },
      .check = CheckPinata,
      .warn = WarnPinata,
  });
}

}  // namespace detip::native::modding::pinatas

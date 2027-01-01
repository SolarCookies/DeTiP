#include "game/modding/variants/variant_meals.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "game/avatar/avatar_types.h"
#include "game/modding/modding_species.h"
#include "game/modding/pinatas/pinata_requirements.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/things/thing_record.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_meal_texts.h"
#include "game/modding/variants/variant_species.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"

namespace detip::native::modding::variants {

namespace {

using nlohmann::json;

constexpr std::string_view kAnimalStats = "aid_statspinata_pinata_actor_animal_";
constexpr std::string_view kMadeProgram = "aid_reqspinata_mods_variants_";
constexpr std::string_view kMadePage = "aid_reqspinata_mods_variantpage_";
constexpr std::string_view kMadeGroup = "aid_taggroup_mods_variants_";
constexpr std::string_view kMadePageGroup = "aid_taggroup_mods_variantpage_";
constexpr std::string_view kMadeTexts = "aid_loctext_mods_variants_";
constexpr std::string_view kMadePageTexts = "aid_loctext_mods_variantpage_";
constexpr std::string_view kGameTexts = "aid_loctext_pinata_text_reqspinata_actor_animal_";
constexpr std::string_view kDiet = "Eat";  // the requirement a grown pinata finds its food by (pinatas::RequirementNames)
constexpr std::string_view kMeals = "AnimalCheckEvents";
constexpr int64_t kEventEaten = 9;  // requirementsEvents_e

// A requirement with every tag that is its item.
struct Wanted {
  const Requirement* requirement = nullptr;
  std::vector<int32_t> items;
};

struct Meals {
  std::map<int32_t, std::vector<Wanted>> wanted;   // by species, in load order: the ones that make a variant of their own
  std::map<int32_t, std::set<int32_t>> fed_only;   // by species
  std::map<std::string, std::string, std::less<>> programs;  // the game's requirement assets and what is opened for them
  std::map<std::string, std::string, std::less<>> texts;     // the texts of the game's requirements and what is shown for them
  std::map<const Requirement*, VariantPage> pages;
};
Meals gMeals;

// The tags that are a requirement's item. It is named by a tag's whole name ("Sweet_bad") or, in older files, by its short
// one ("sunflower"), and every other tag of the same short name is the item too: a sunflower bought is the plant, and what
// a pinata eats of it is its head.
std::vector<int32_t> ItemTags(const std::string& item) {
  std::string short_name = Lowered(item);
  if (const int32_t tag = things::TagNamed(item); tag != tags::kNoTag) {
    short_name = Lowered(support::supportPinataTagGetShortestName(tag));
  }
  std::vector<int32_t> items;
  for (int32_t tag = tags::kNullTag; tag < tags::End(); ++tag) {
    if (tags::IsTag(tag) && Lowered(support::supportPinataTagGetShortestName(tag)) == short_name) {
      items.push_back(tag);
    }
  }
  return items;
}

// A species as the assets made for it are named.
std::string AssetNameOf(int32_t species) {
  return tags::Info(species).mod != nullptr ? tags::Token(species) : std::to_string(species);
}

// The name of a species' requirement asset; empty when it has no record.
std::string ProgramNameOf(int32_t species, uint32_t requirement) {
  const std::string stats = tags::Info(species).mod != nullptr ? std::format("{}{}", kAnimalStats, tags::Token(species)) : things::StatsAssetOf(species);
  things::StatsRecord record;
  std::string why;
  if (!record.Read(assets::ReadAsset(stats, &why).Text(), &why)) {
    platform::LogWarn("variants: {} cannot be read: {}", stats, why);
    return {};
  }
  std::string name = record.CommonText(things::kRequirementsFilter);
  const size_t star = name.find('*');
  return star != std::string::npos ? name.replace(star, 1, support::supportPinataReqName(requirement)) : std::string();
}

json EntriesOf(const std::string& program) {
  std::string why;
  const json file = assets::HasAsset(program) ? json::parse(assets::ReadAsset(program, &why).Text(), nullptr, false) : json();
  return file.is_object() && file.contains("entries") ? file["entries"] : json::array();
}

std::vector<uint8_t> BytesOf(const json& file) {
  const std::string text = file.dump();
  return {text.begin(), text.end()};
}

// The game opens `entries` from now on where it opened the requirement asset `program`.
bool Replace(int32_t species, uint32_t requirement, const std::string& program, json entries) {
  const std::string name = std::format("{}{}_{}", kMadeProgram, AssetNameOf(species), Lowered(support::supportPinataReqName(requirement)));
  std::string why;
  if (!assets::MakeAsset(name, BytesOf({{"asset", name}, {"entries", std::move(entries)}}), &why)) {
    platform::LogWarn("variants: {} cannot be made: {}", name, why);
    return false;
  }
  gMeals.programs[program] = name;
  return true;
}

// The species eats these too: "or the food is of the tag" after its own diet.
void ExtendDiet(int32_t species, const std::set<int32_t>& items) {
  const auto requirement = static_cast<uint32_t>(pinatas::RequirementNamed(kDiet));
  const std::string program = ProgramNameOf(species, requirement);
  if (program.empty()) {
    return;
  }
  json entries = EntriesOf(program);
  std::string names;
  for (const int32_t tag : items) {
    std::string why;
    const std::optional<json> added = pinatas::ProgramOfFoods(json::array({support::supportPinataTagName(tag)}), &why);
    if (!added) {
      platform::LogWarn("variants: {} cannot join a diet: {}", support::supportPinataTagName(tag), why);
      continue;
    }
    if (!entries.empty()) {
      entries.push_back({{"test", "Or"}});
    }
    entries.insert(entries.end(), (*added)["entries"].begin(), (*added)["entries"].end());
    names += std::format("{}{}", names.empty() ? "" : ", ", support::supportPinataTagName(tag));
  }
  if (Replace(species, requirement, program, std::move(entries))) {
    platform::LogInfo("variants: a grown {} eats these too: {}", SpeciesRowOf(species), names);
  }
}

// A tag group of these tags.
bool MakeGroup(const std::string& name, const std::vector<int32_t>& items) {
  json tags = json::array();
  for (const int32_t tag : items) {
    tags.push_back({{"typeId", "TagId"}, {"tagDb", tag}, {"mask", 0}});
  }
  std::string why;
  if (!assets::MakeAsset(name, BytesOf({{"asset", name}, {"tagNullIndex", 1}, {"items", std::move(tags)}}), &why)) {
    platform::LogWarn("variants: {} cannot be made: {}", name, why);
    return false;
  }
  return true;
}

// The game's variant of the species comes of eating the requirement's item instead: the tag group its requirement asks to
// have been eaten made a group of the item's.
void ReplaceItem(int32_t species, const Requirement& requirement, const std::vector<int32_t>& items) {
  const auto variant = static_cast<uint32_t>(requirement.replaces) - static_cast<uint32_t>(Replaces::kVariant1);
  const uint32_t index = static_cast<uint32_t>(pinatas::RequirementNamed("Variant1")) + variant;
  const std::string program = ProgramNameOf(species, index);
  json entries = program.empty() ? json::array() : EntriesOf(program);
  const auto meal = std::ranges::find_if(entries, [](const json& entry) { return entry.value("test", std::string()) == kMeals && entry.value("eventId", int64_t{0}) == kEventEaten; });
  if (meal == entries.end()) {
    platform::LogWarn("variants: {}: the game's variant {} of its species does not come of eating, so its item stays out", requirement.path, variant + 1);
    return;
  }
  const std::string group = std::format("{}{}_{}", kMadeGroup, AssetNameOf(species), variant + 1);
  if (!MakeGroup(group, items)) {
    return;
  }
  (*meal)["taggroup"] = group;
  if (const std::string texts = std::format("{}{}_{}", kMadeTexts, AssetNameOf(species), variant + 1); MakeMealTexts(texts, items)) {
    const std::string animal = tags::Info(species).mod != nullptr ? tags::Token(species) : Lowered(support::supportPinataTagGetShortestName(species));
    gMeals.texts[std::format("{}{}_{}", kGameTexts, animal, Lowered(support::supportPinataReqName(index)))] = texts;
  }
  if (Replace(species, index, program, std::move(entries))) {
    platform::LogInfo("variants: a {} becomes its variant {} by eating {} now ({})", SpeciesRowOf(species), variant + 1, requirement.item, requirement.path);
  }
}

// "Has eaten one of these", in the form of the requirements of the game's own variants.
void MakePage(const Wanted& wanted) {
  const size_t number = gMeals.pages.size();
  const std::string name = std::format("{}{}", kMadePage, number);
  const std::string group = std::format("{}{}", kMadePageGroup, number);
  if (!MakeGroup(group, wanted.items)) {
    return;
  }
  const json meal = {{"test", kMeals}, {"maturity", 1}, {"state", 1}, {"eventId", kEventEaten}, {"number", 1}, {"taggroup", group}, {"thisVisit", 0}, {"value", 0}, {"level", 0}, {"size", 0}, {"variant", 0}, {"weight", 0}};
  std::string why;
  if (assets::MakeAsset(name, BytesOf({{"asset", name}, {"entries", json::array({meal})}}), &why)) {
    const std::string texts = std::format("{}{}", kMadePageTexts, number);
    gMeals.pages[wanted.requirement] = {.program = name, .texts = MakeMealTexts(texts, wanted.items) ? texts : std::string()};
  } else {
    platform::LogWarn("variants: {} cannot be made: {}", name, why);
  }
}

// Whether the game would let a pinata change now (supportPinataAnimalEvolveGetTypePossible), and it is one that can: an
// animal that lives in the garden and is no variant.
bool CanChange(avatar::avatarInst_s* actor) {
  using namespace support::pinata_animal;
  if (TagClassOf(actor) != 0 || Body(actor) == nullptr || support::supportPinataAnimalMayChange(actor) == 0) {
    return false;
  }
  return BodyFlag(Body(actor), pinataactor::kFlagResident) != 0 && support::supportPinataAnimalIsVariant(actor) == 0;
}

}  // namespace

void VariantMealsRead() {
  gMeals = {};
  std::map<int32_t, std::set<int32_t>> diets;
  std::map<std::pair<int32_t, Replaces>, Wanted> replaced;  // of two requirements for one look the last is worn
  for (const Requirement& requirement : LoadedVariantAssets().requirements) {
    std::vector<std::string> unknown;
    const std::vector<int32_t> covered = SpeciesOf(requirement, &unknown);
    for (const std::string& name : unknown) {
      platform::LogWarn("variants: {}: there is no pinata \"{}\"", requirement.path, name);
    }
    if (requirement.item.empty() || (requirement.replaces != Replaces::kNew && !requirement.replace_item)) {
      continue;
    }
    Wanted wanted{.requirement = &requirement, .items = ItemTags(requirement.item)};
    if (wanted.items.empty()) {
      platform::LogWarn("variants: {}: the game has no \"{}\", so no pinata becomes it", requirement.path, requirement.item);
      continue;
    }
    if (requirement.replaces == Replaces::kNew) {
      MakePage(wanted);
    }
    for (const int32_t species : covered) {
      if (requirement.add_to_diet) {
        diets[species].insert(wanted.items.begin(), wanted.items.end());
        if (requirement.fed_only) {
          gMeals.fed_only[species].insert(wanted.items.begin(), wanted.items.end());
        }
      }
      if (requirement.replaces == Replaces::kNew) {
        gMeals.wanted[species].push_back(wanted);
      } else if (HasItem(requirement.replaces)) {
        replaced[{species, requirement.replaces}] = wanted;
      }
    }
  }
  for (const auto& [species, items] : diets) {
    ExtendDiet(species, items);
  }
  for (const auto& [look, wanted] : replaced) {
    ReplaceItem(look.first, *wanted.requirement, wanted.items);
  }
}

const Requirement* VariantOfMeal(avatar::avatarInst_s* actor, const avatar::avatarInst_s* food) {
  const auto found = gMeals.wanted.find(actor->_pinata.tag);
  if (found == gMeals.wanted.end() || food == nullptr || !CanChange(actor)) {
    return nullptr;
  }
  const auto wanted = std::ranges::find_if(found->second, [&](const Wanted& entry) { return std::ranges::contains(entry.items, food->_pinata.tag); });
  return wanted != found->second.end() ? wanted->requirement : nullptr;
}

std::vector<const Requirement*> VariantsOfSpecies(int32_t species) {
  std::vector<const Requirement*> variants;
  if (const auto found = gMeals.wanted.find(species); found != gMeals.wanted.end()) {
    std::ranges::transform(found->second, std::back_inserter(variants), &Wanted::requirement);
  }
  return variants;
}

bool IsVariantItemOf(int32_t species, int32_t food) {
  const auto found = gMeals.wanted.find(species);
  return found != gMeals.wanted.end() && std::ranges::any_of(found->second, [&](const Wanted& entry) { return std::ranges::contains(entry.items, food); });
}

bool EatenOnlyWhenFed(int32_t species, int32_t food) {
  const auto found = gMeals.fed_only.find(species);
  return found != gMeals.fed_only.end() && found->second.contains(food);
}

const char* VariantProgramFor(std::string_view asset) {
  if (gMeals.programs.empty()) {
    return nullptr;
  }
  const auto found = gMeals.programs.find(asset);
  return found != gMeals.programs.end() ? found->second.c_str() : nullptr;
}

const char* VariantTextsFor(std::string_view asset) {
  if (gMeals.texts.empty()) {
    return nullptr;
  }
  const auto found = gMeals.texts.find(Lowered(asset));
  return found != gMeals.texts.end() ? found->second.c_str() : nullptr;
}

const VariantPage* VariantPageOf(const Requirement& requirement) {
  const auto found = gMeals.pages.find(&requirement);
  return found != gMeals.pages.end() ? &found->second : nullptr;
}

}  // namespace detip::native::modding::variants

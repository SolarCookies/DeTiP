#include "game/modding/variants/variant_meal_texts.h"

#include <algorithm>
#include <array>
#include <format>
#include <string_view>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "game/modding/things/thing_class.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"

namespace detip::native::modding::variants {

namespace {

using nlohmann::json;

constexpr std::string_view kMeals = "AnimalCheckEvents";
constexpr std::string_view kMealLine = "AnimalCheckEvents__0";  // the first of its kind in a requirement
constexpr std::string_view kNameLine = "__name";                // what the key of a thing's name ends in, after its class
constexpr std::string_view kSeeds = "Seed_";
constexpr int64_t kEventEaten = 9;  // requirementsEvents_e

// The requirements whose words are of the item they ask for. A mate's are not: its one sweet stands for each species' own.
constexpr std::array kSpokenRequirements = {"variant1", "variant2", "variant3", "resident", "evolve"};

// A text asset of the game whose first line says that one of these has been eaten.
struct Sentence {
  std::vector<int32_t> items;
  std::string texts;
};

json ReadJson(const std::string& name) {
  std::string why;
  return assets::HasAsset(name) ? json::parse(assets::ReadAsset(name, &why).Text(), nullptr, false) : json();
}

std::vector<int32_t> TagsOfGroup(const std::string& group) {
  std::vector<int32_t> tags;
  const json file = ReadJson(group);
  if (file.is_object() && file.contains("items")) {
    for (const json& item : file["items"]) {
      tags.push_back(item.value("tagDb", tags::kNoTag));
    }
  }
  return tags;
}

// The sentence of a requirement whose first meal is one of a group.
void AddSentence(const std::string& program, const std::string& texts, std::vector<Sentence>& sentences) {
  const json file = assets::HasAsset(texts) ? ReadJson(program) : json();
  if (!file.is_object() || !file.contains("entries")) {
    return;
  }
  const json& entries = file["entries"];
  const auto meal = std::ranges::find_if(entries, [](const json& entry) { return entry.value("test", std::string()) == kMeals; });
  if (meal == entries.end() || meal->value("eventId", int64_t{0}) != kEventEaten || meal->value("number", int64_t{0}) != 1) {
    return;
  }
  if (std::vector<int32_t> items = TagsOfGroup(meal->value("taggroup", std::string())); !items.empty()) {
    sentences.push_back({.items = std::move(items), .texts = texts});
  }
}

// Every such text of the game's species, read the first time a mod's requirement needs one.
const std::vector<Sentence>& Sentences() {
  static const std::vector<Sentence> sentences = [] {
    std::vector<Sentence> all;
    for (int32_t tag = tags::kBaseSpeciesFirstTag; tag < tags::kBaseSpeciesFirstTag + static_cast<int32_t>(tags::kBaseSpeciesCount); ++tag) {
      const std::string animal = things::Lowered(support::supportPinataTagName(tag));
      for (const char* const requirement : kSpokenRequirements) {
        AddSentence(std::format("aid_reqspinata_pinata_actor_{}_{}", animal, requirement), std::format("aid_loctext_pinata_text_reqspinata_actor_{}_{}", animal, requirement), all);
      }
    }
    return all;
  }();
  return sentences;
}

// The sentence that is of an item and of nothing the requirement does not ask for; null for none.
const Sentence* SentenceOf(int32_t item, const std::vector<int32_t>& items) {
  const auto found = std::ranges::find_if(Sentences(), [&](const Sentence& sentence) {
    return std::ranges::contains(sentence.items, item) && std::ranges::all_of(sentence.items, [&](int32_t tag) { return std::ranges::contains(items, tag); });
  });
  return found != Sentences().end() ? &*found : nullptr;
}

// The item's name as the requirement's line.
void SayName(std::string_view, std::vector<assets::TextLine>& lines) {
  const auto name = std::ranges::find_if(lines, [](const assets::TextLine& line) { return line.key.ends_with(kNameLine); });
  if (name != lines.end()) {
    lines.push_back({.key = std::string(kMealLine), .text = std::string(name->text)});
  }
}

}  // namespace

bool MakeMealTexts(const std::string& name, const std::vector<int32_t>& items) {
  std::vector<int32_t> spoken = items;  // a plant and its flower before its seed, which has the same short name
  std::ranges::stable_partition(spoken, [](int32_t tag) { return !std::string_view(support::supportPinataTagName(tag)).starts_with(kSeeds); });
  std::string why;
  for (const int32_t item : spoken) {
    if (const Sentence* const sentence = SentenceOf(item, items); sentence != nullptr) {
      return assets::MakeTexts(name, sentence->texts, [](std::string_view, std::vector<assets::TextLine>&) {}, &why);
    }
  }
  const auto named = std::ranges::find_if(spoken, [](int32_t item) { return assets::HasAsset(things::TextsAssetOf(item)); });
  if (named != spoken.end() && assets::MakeTexts(name, things::TextsAssetOf(*named), SayName, &why)) {
    return true;
  }
  platform::LogWarn("variants: there are no words for a meal of {}: {}", spoken.empty() ? "nothing" : support::supportPinataTagName(spoken.front()), why);
  return false;
}

}  // namespace detip::native::modding::variants

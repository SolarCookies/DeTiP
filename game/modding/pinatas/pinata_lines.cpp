#include "game/modding/pinatas/pinata_lines.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <map>
#include <optional>
#include <string_view>
#include <utility>

#include "assets/asset_csv.h"
#include "fabric/content/localisation.h"
#include "game/modding/items/item_register.h"
#include "game/modding/things/thing_class.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/home_sites.h"
#include "game/tags/tags.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::modding::pinatas {

namespace {

using json = nlohmann::json;

constexpr std::string_view kEnglish = "englishus";
constexpr std::string_view kTextAssets = "aid_loctext_pinata_text_reqspinata_actor_animal_";
constexpr std::string_view kSpeciesTexts = "aid_loctext_pinata_text_actor_animal_";
constexpr std::string_view kNameLine = "animal__name";
constexpr std::string_view kHomeGroups = "aid_taggroup_pinata_basic_avatar_home_";
constexpr int64_t kTenths = 10;  // an area is tenths of the square pinometers its line shows

// The requirements the game shows the lines of (the journal, the first sighting).
constexpr std::array<std::string_view, 6> kShownRequirements = {"approach", "enter", "mate", "resident", "initial", "unblock"};

// A test that shows a line and the operand that is the number in it, empty for none.
struct ShownTest {
  std::string_view test;
  std::string_view number;
  int64_t unit = 1;       // the operand's worth of one in the line
  bool anyNumber = false;  // the words are the same for one and for more
};
constexpr std::array kShownTests = {
    ShownTest{"PlayerHasAttainedLevel", "level", 1, true},
    ShownTest{"LocalPlayerHasAttainedLevel", "level", 1, true},
    ShownTest{"GardenContainsTagGroup", "number"},
    ShownTest{"AnimalCheckEvents", "number"},
    ShownTest{"GardenSurfaceCoverSingle", "area", kTenths},
    ShownTest{"GardenSurfaceCoverMultiple", "area", kTenths},
    ShownTest{"GardenSurfaceCoverMultipleTagGroup", "area", kTenths},
    ShownTest{"AnimalHasAccessory", ""},
    ShownTest{"TargetIsOfType", ""},
    ShownTest{"TargetIsOfTagGroup", ""},
    ShownTest{"PlayerHasStat", "count"},
};

const ShownTest* ShownTestOf(const json& entry) {
  const auto found = std::ranges::find(kShownTests, entry["test"].get_ref<const std::string&>(), &ShownTest::test);
  return found != kShownTests.end() ? &*found : nullptr;
}

// A language's texts of the game's species: by the asset's name, a space and the line's key.
using Texts = std::map<std::string, std::string, std::less<>>;

// The texts of the language last asked for: a language is loaded once, and every made asset asks for it then.
const Texts& TextsIn(std::string_view language) {
  static std::string held;
  static Texts texts;
  if (held == language) {
    return texts;
  }
  held = language;
  texts.clear();
  assets::CsvTable csv;
  std::string why;
  if (!csv.Load(platform::ContentRoot() / "texts" / std::format("{}.csv", language), &why)) {
    platform::LogWarn("mods: the game's {} lines for the species' requirements cannot be read: {}", language, why);
    return texts;
  }
  const int32_t asset = csv.Column("asset");
  const int32_t key = csv.Column("key");
  const int32_t text = csv.Column("text");
  for (size_t row = 0; row < csv.RowCount(); ++row) {
    const std::string_view name = csv.Field(row, asset);
    if (name.starts_with(kTextAssets) || (name.starts_with(kSpeciesTexts) && csv.Field(row, key) == kNameLine)) {
      texts.emplace(std::format("{} {}", name, csv.Field(row, key)), csv.Field(row, text));
    }
  }
  return texts;
}

std::string TextIn(std::string_view language, const std::string& asset, const std::string& line) {
  const Texts& texts = TextsIn(language);
  const auto found = texts.find(std::format("{} {}", asset, line));
  return found != texts.end() ? found->second : std::string();
}

// The tag group a test asks for, empty for none.
std::string GroupOf(const json& entry) {
  const auto group = entry.find("taggroup");
  return group != entry.end() && group->is_string() ? group->get<std::string>() : std::string();
}

// A line of one of the game's species: the entry it is for and where its words are.
struct GameLine {
  json entry;
  std::string asset;
  std::string key;
};

// The keys of a program's lines: each test with how many of its kind came before it.
class LineKeys {
 public:
  std::string Next(const json& entry) {
    const std::string test = entry["test"].get<std::string>();
    return std::format("{}__{}", test, counts_[test]++);
  }

 private:
  std::map<std::string, int> counts_;
};

void AddLinesOf(int32_t species, std::vector<GameLine>& lines) {
  const std::string animal = things::Lowered(support::supportPinataTagName(species)).substr(std::string_view("animal_").size());
  const std::string ownName = GameNameIn(kEnglish, species);
  for (const std::string_view requirement : kShownRequirements) {
    const std::string texts = std::format("{}{}_{}", kTextAssets, animal, requirement);
    const std::string asset = std::format("aid_reqspinata_pinata_actor_animal_{}_{}", animal, requirement);
    if (!assets::HasAsset(texts) || !assets::HasAsset(asset)) {
      continue;
    }
    std::string why;
    const json program = json::parse(assets::ReadAsset(asset, &why).Text(), nullptr, false);
    if (!program.is_object() || !program.contains("entries")) {
      continue;
    }
    LineKeys keys;
    for (const json& entry : program["entries"]) {
      const std::string key = keys.Next(entry);
      const std::string words = ShownTestOf(entry) != nullptr ? TextIn(kEnglish, texts, key) : std::string();
      // A line that names its own species ("You'll need a yam to catch a Sweetle.") is for no other, but for one that asks for
      // the species' home, as another may live there.
      const bool forAnyone = ownName.empty() || words.find(ownName) == std::string::npos || GroupOf(entry).starts_with(kHomeGroups);
      if (!words.empty() && forAnyone) {
        lines.push_back({entry, texts, key});
      }
    }
  }
}

// Every line of the game's species, read the first time a mod's requirement needs one.
const std::vector<GameLine>& GameLines() {
  static const std::vector<GameLine> lines = [] {
    std::vector<GameLine> all;
    for (int32_t tag = tags::kBaseSpeciesFirstTag; tag < tags::kBaseSpeciesFirstTag + static_cast<int32_t>(tags::kBaseSpeciesCount); ++tag) {
      AddLinesOf(tag, all);
    }
    return all;
  }();
  return lines;
}

// The operands a line depends on. The rest are how a test is done, which the game's own programs differ in for the same
// words.
json AskedBy(const json& entry, const ShownTest& shown) {
  json asked = json::object();
  for (const char* const operand : {"taggroup", "altTaggroup", "surfaceTagGroup", "tag", "stat", "eventId", "residency", "variant"}) {
    if (const auto found = entry.find(operand); found != entry.end() && operand != shown.number) {
      asked[operand] = *found;
    }
  }
  if (entry.contains("maturity")) {
    asked["grown"] = entry["maturity"] == 4;
  }
  return asked;
}

int64_t NumberOf(const json& entry, const ShownTest& shown) {
  return shown.number.empty() ? 0 : entry[std::string(shown.number)].get<int64_t>();
}

void FindGameLine(const json& entry, const ShownTest& shown, LineSource& source) {
  const json asked = AskedBy(entry, shown);
  const int64_t number = NumberOf(entry, shown);
  for (const GameLine& line : GameLines()) {
    if (line.entry["test"] != entry["test"] || AskedBy(line.entry, shown) != asked) {
      continue;
    }
    const int64_t theirs = NumberOf(line.entry, shown);
    if (theirs == number) {
      source.asset = line.asset;
      source.line = line.key;
      source.from = 0;
      source.to = 0;
      return;
    }
    const bool whole = number % shown.unit == 0 && theirs % shown.unit == 0;
    const int64_t from = theirs / shown.unit;
    const int64_t to = number / shown.unit;
    const bool alike = shown.anyNumber || (from > 1 && to > 1);
    if (source.asset.empty() && whole && alike && TextIn(kEnglish, line.asset, line.key).find(std::to_string(from)) != std::string::npos) {
      source.asset = line.asset;
      source.line = line.key;
      source.from = from;
      source.to = to;
    }
  }
}

// `text` with the first number that is `from` as `to`.
std::string WithNumber(std::string text, int64_t from, int64_t to) {
  const std::string old = std::to_string(from);
  const auto digit = [&text](size_t at) { return at < text.size() && std::isdigit(static_cast<unsigned char>(text[at])) != 0; };
  for (size_t at = text.find(old); at != std::string::npos; at = text.find(old, at + 1)) {
    if (!digit(at + old.size()) && (at == 0 || !digit(at - 1))) {
      return text.replace(at, old.size(), std::to_string(to));
    }
  }
  return {};
}

// What to say of a test on a mod's home, empty for any other.
std::string WordsOfModsHome(const json& entry) {
  const std::string group = GroupOf(entry);
  if (!group.starts_with(kHomeGroups)) {
    return {};
  }
  for (const int32_t home : tags::ClassModTags(things::ClassOfTagName(tags::kHomePrefix)->tagClass)) {
    if (const items::Item* const item = items::ItemOf(home); item != nullptr && group == std::format("{}{}", tags::kGroupPrefix, things::OwnGroupOf(home))) {
      const auto name = item->texts.find("name");
      return name != item->texts.end() ? std::format("There is a {} in the garden.", name->second) : std::string();
    }
  }
  return {};
}

// Where the words of a test come from when its step has none.
void FindWords(const json& entry, const ShownTest& shown, LineSource& source) {
  FindGameLine(entry, shown, source);
  if (source.asset.empty()) {
    source.text = WordsOfModsHome(entry);
  }
}

}  // namespace

bool ShowsLines(std::string_view requirement) {
  return std::ranges::find(kShownRequirements, requirement) != kShownRequirements.end();
}

std::vector<LineSource> HomeLinesOf(const json& program, std::string_view homeGroup) {
  std::vector<LineSource> lines;
  LineKeys keys;
  for (const json& entry : program["entries"]) {
    LineSource source{.key = keys.Next(entry)};
    if (GroupOf(entry) == homeGroup) {
      FindWords(entry, *ShownTestOf(entry), source);
      lines.push_back(std::move(source));
    }
  }
  return lines;
}

std::vector<LineSource> LinesOf(const json& steps, const json& program, const std::string& where) {
  std::vector<LineSource> lines;
  LineKeys keys;
  const json& entries = program["entries"];
  for (size_t i = 0; i < steps.size(); ++i) {
    const json& entry = entries[i + 1];  // after the section the program is in
    const std::string key = keys.Next(entry);
    const ShownTest* const shown = ShownTestOf(entry);
    LineSource source{.key = key};
    if (const auto text = steps[i].find("text"); text != steps[i].end() && text->is_string()) {
      source.text = text->get<std::string>();
      source.where = fabric::content::FieldKey(fabric::content::ElementKey(where, i), "text");
    }
    if (shown == nullptr && source.text.empty()) {
      continue;
    }
    if (source.text.empty()) {
      FindWords(entry, *shown, source);
    }
    lines.push_back(std::move(source));
  }
  return lines;
}

std::string GameNameIn(std::string_view language, int32_t species) {
  return TextIn(language, things::TextsAssetOf(species), std::string(kNameLine));
}

std::vector<assets::TextLine> WordsOf(const std::vector<LineSource>& lines, std::string_view language) {
  std::vector<assets::TextLine> words;
  for (const LineSource& line : lines) {
    std::string text;
    if (!line.text.empty()) {
      text = line.where.empty() ? line.text : fabric::content::TranslateTo(language, line.where, line.text);
    } else if (!line.asset.empty()) {
      text = TextIn(language, line.asset, line.line);
      text = line.from != line.to ? WithNumber(std::move(text), line.from, line.to) : text;
    }
    if (!text.empty()) {
      words.push_back({line.key, std::move(text)});
    }
  }
  return words;
}

}  // namespace detip::native::modding::pinatas

#include "game/modding/ui/ui_things.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <thread>
#include <unordered_map>
#include <utility>

#include "assets/asset_csv.h"
#include "assets/asset_made_store.h"
#include "fabric/content/classes.h"
#include "fabric/content/content.h"
#include "fabric/fabric.h"
#include "fabric/names.h"
#include "fabric/ui/document.h"
#include "fabric/ui/widgets.h"
#include "game/modding/items/item_asset.h"
#include "game/modding/items/item_register.h"
#include "game/modding/pinatas/pinata_asset.h"
#include "game/modding/things/thing_class.h"
#include "game/modding/ui/ui_library.h"
#include "game/tags/tags.h"

namespace detip::native::modding::ui {

namespace {

using fabric::ui::Json;
using fabric::ui::Thing;

constexpr std::string_view kStatsType = "statspinata";
constexpr std::string_view kStatsPrefix = "aid_statspinata_pinata_";
constexpr std::string_view kTextPrefix = "aid_loctext_pinata_text_";
constexpr std::string_view kAidPrefix = "aid_";
constexpr std::string_view kNameKeyEnd = "__name";  // the line of a thing's texts that is its name: "animal__name"
constexpr std::string_view kUsualLanguage = "englishus";
constexpr int kReaders = 4;
constexpr const char* kTagField = "ownTag";
constexpr const char* kNameField = "name";
constexpr const char* kIconField = "icon";
constexpr const char* kScaleField = "drawnScale";
constexpr const char* kFiltersField = "assetFilters";
constexpr const char* kWornAtField = "accessoryPos";
constexpr std::array<const char*, 3> kVariantFields = {"variant1ColourDisplacement", "variant2ColourDisplacement", "variant3ColourDisplacement"};

// The folder of each kind of stats file, by the kind in its name; one that isn't here is in a folder of its own word.
constexpr std::array<std::pair<std::string_view, std::string_view>, 27> kFolders = {{
    {"actor_animal", "Animals"},
    {"actor_helper", "Helpers"},
    {"avatar_accessory", "Accessories"},
    {"avatar_bifplant", "Plants"},
    {"avatar_biftree", "Trees"},
    {"avatar_bud", "Buds"},
    {"avatar_contract", "Contracts"},
    {"avatar_crate", "Crates"},
    {"avatar_egg", "Eggs"},
    {"avatar_fence", "Fences"},
    {"avatar_fertiliser", "Fertilisers"},
    {"avatar_flowerhead", "Flower heads"},
    {"avatar_fruit", "Fruits"},
    {"avatar_home", "Homes"},
    {"avatar_houseblock", "Home sites"},
    {"avatar_lifesweet", "Life sweets"},
    {"avatar_packet", "Packets"},
    {"avatar_prop", "Props"},
    {"avatar_seed", "Seeds"},
    {"avatar_shopkeeper", "Shopkeepers"},
    {"avatar_surface", "Surfaces"},
    {"avatar_sweet", "Sweets"},
    {"avatar_vegetable", "Vegetables"},
    {"avatar_zzsignpost", "Signposts"},
    {"avatar_zztoy", "Toys"},
    {"avatar_zztrap", "Traps"},
    {"avatar_zztrickstick", "Trick sticks"},
}};

std::string FolderOf(std::string_view kind) {
  const auto known = std::find_if(kFolders.begin(), kFolders.end(), [kind](const auto& folder) { return folder.first == kind; });
  if (known != kFolders.end()) {
    return std::string(known->second);
  }
  std::string_view word = kind.substr(kind.find('_') + 1);
  if (word.starts_with("zz")) {
    word.remove_prefix(2);
  }
  return fabric::ui::Readable(word);
}

// The names of things by the text asset each stands in, in a language.
std::unordered_map<std::string, std::string> ReadNames(std::string_view language) {
  std::unordered_map<std::string, std::string> names;
  const std::string code(language.empty() ? kUsualLanguage : language);
  std::string why;
  const assets::ContentBytes bytes = ReadLibraryFile(assets::ServiceContent() / "texts" / (code + ".csv"), &why);
  assets::CsvTable table;
  if (!bytes || !table.Parse(bytes.Text(), &why)) {
    return code != kUsualLanguage ? ReadNames(kUsualLanguage) : names;
  }
  const int32_t asset = table.Column("asset");
  const int32_t key = table.Column("key");
  const int32_t text = table.Column("text");
  for (size_t row = 0; row < table.RowCount(); ++row) {
    if (table.Field(row, key).ends_with(kNameKeyEnd)) {
      names.emplace(table.Field(row, asset), table.Field(row, text));
    }
  }
  return names;
}

// The names of the game's things and of those made for a mod.
std::unordered_map<std::string, std::string> AllNames(std::string_view language, const MadeNames& made) {
  std::unordered_map<std::string, std::string> names = ReadNames(language);
  for (const MadeName& one : made) {
    const auto like = names.find(one.like);
    if (std::string name = one.name.empty() && like != names.end() ? like->second : one.name; !name.empty()) {
      names.insert_or_assign(one.texts, std::move(name));
    }
  }
  return names;
}

// The part of the stats every kind has, however deep its own keep it: the one with its tag.
const Json* FindCommon(const Json& value) {
  if (!value.is_object()) {
    return nullptr;
  }
  if (value.contains(kTagField)) {
    return &value;
  }
  for (const Json& held : value) {
    if (const Json* common = FindCommon(held)) {
      return common;
    }
  }
  return nullptr;
}

// Every other asset the stats name, each once, by the field that names it first.
void AddParts(const Json& value, std::string_view field, std::set<std::string>& seen, std::vector<Thing::Part>& parts) {
  if (value.is_string()) {
    const std::string& text = value.get_ref<const std::string&>();
    if (text.starts_with(kAidPrefix) && seen.insert(text).second) {
      parts.push_back({fabric::ui::Readable(field), text});
    }
  } else if (value.is_object()) {
    for (const auto& [name, held] : value.items()) {
      AddParts(held, name, seen, parts);
    }
  } else if (value.is_array()) {
    for (const Json& held : value) {
      AddParts(held, field, seen, parts);
    }
  }
}

template <typename T>
T NumberMember(const Json& object, const char* key, T otherwise) {
  const Json* const value = fabric::ui::FindMember(object, key);
  return value != nullptr && value->is_number() ? value->get<T>() : otherwise;
}

ThingFacts ReadFacts(const Json& stats, const Json& common, std::string_view kind) {
  ThingFacts facts{.kind = std::string(kind), .word = fabric::Lower(fabric::ui::TextMember(common, kNameField)), .scale = NumberMember(common, kScaleField, 1.0f)};
  if (const Json* const filters = fabric::ui::FindMember(common, kFiltersField)) {
    facts.model = fabric::ui::TextMember(*filters, "defaultModel");
    facts.clips = fabric::ui::TextMember(*filters, "animFilter");
    facts.requirements = fabric::ui::TextMember(*filters, "requirementsFilter");
  }
  const Json* const record = fabric::ui::FindMember(stats, "record");
  if (record == nullptr) {
    return facts;
  }
  facts.worn_at = NumberMember(*record, kWornAtField, -1);
  if (const Json* const evolve = fabric::ui::FindMember(*record, "evolve")) {
    for (size_t i = 0; i < kVariantFields.size(); ++i) {
      facts.variant_colours[i] = NumberMember(*evolve, kVariantFields[i], 0);
    }
  }
  return facts;
}

// The tag of each stats file, by the file's name. The game puts it into the stats as it opens them (stats_manager.cpp,
// meLoadStats): what the file itself says is a number of an older list, right for the animals and few others.
using StatsTags = std::unordered_map<std::string, int32_t>;

StatsTags FindStatsTags() {
  StatsTags found;
  for (int32_t tag_class = 0; tag_class < things::kClassCount; ++tag_class) {
    for (const int32_t tag : things::GameTagsOf(tag_class)) {
      found.emplace(things::ClassOf(tag_class).StatsAsset(things::AssetIdOf(tag)), tag);
    }
  }
  for (int32_t tag = tags::kFirstModTag; tag < tags::End(); ++tag) {
    found.emplace(things::StatsAssetOf(tag), tag);
  }
  return found;
}

struct ReadThing {
  TaggedThing tagged;
  std::string short_name;  // the game's own word for it, which tells apart what the player sees by one name ("Egg")
};

std::optional<ReadThing> Read(const assets::IndexRow& row, const std::unordered_map<std::string, std::string>& names, const StatsTags& tags_of) {
  const assets::ContentBytes bytes = ReadLibraryFile(assets::ServiceContent() / row.file, nullptr);
  const Json stats = Json::parse(bytes.Text(), nullptr, false);
  const Json* const common = stats.is_object() ? FindCommon(stats) : nullptr;
  const auto tag = tags_of.find(row.name);
  if (common == nullptr || tag == tags_of.end()) {
    return std::nullopt;
  }
  // "actor_animal_12" is the thing's kind and its number in it. What is made for a mod may be named otherwise.
  std::string_view stem = row.name;
  if (stem.starts_with(kStatsPrefix)) {
    stem.remove_prefix(kStatsPrefix.size());
  }
  const std::string_view kind = stem.substr(0, stem.rfind('_'));
  ReadThing read{.tagged = {.tag = tag->second, .thing = {}, .facts = ReadFacts(stats, *common, kind)}, .short_name = fabric::ui::TextMember(*common, kNameField)};
  Thing& thing = read.tagged.thing;
  const std::string texts = std::string(kTextPrefix) + std::string(stem);
  const auto name = names.find(texts);
  thing.name = name != names.end() && !name->second.empty() ? name->second : fabric::ui::Readable(read.short_name);
  if (thing.name.empty()) {
    thing.name = std::string(stem);
  }
  std::replace(thing.name.begin(), thing.name.end(), '/', ' ');
  thing.key = tags::Info(read.tagged.tag).key;
  thing.icon = fabric::ui::TextMember(*common, kIconField);
  thing.path = FolderOf(kind);
  thing.parts.push_back({"Stats", row.name});
  std::set<std::string> seen{row.name};
  if (assets::ServiceIndex().FindName(texts) >= 0) {
    thing.parts.push_back({"Texts", texts});
    seen.insert(texts);
  }
  AddParts(stats, {}, seen, thing.parts);
  return read;
}

// Every stats file read, in the index's order, by a few threads: most of the time goes to waiting for the disk.
std::vector<ReadThing> ReadEach(const std::unordered_map<std::string, std::string>& names, const std::atomic<bool>& stopping) {
  const assets::Index& index = assets::ServiceIndex();
  std::vector<uint32_t> rows;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    if (index.Row(i).type == kStatsType) {
      rows.push_back(i);
    }
  }
  const StatsTags tags_of = FindStatsTags();
  std::vector<std::optional<ReadThing>> found(rows.size());
  std::atomic<size_t> next = 0;
  const auto work = [&] {
    for (size_t at = next++; at < rows.size() && !stopping; at = next++) {
      found[at] = Read(index.Row(rows[at]), names, tags_of);
    }
  };
  {
    std::vector<std::jthread> readers;
    for (int i = 0; i < kReaders; ++i) {
      readers.emplace_back(work);
    }
  }
  std::vector<ReadThing> read;
  read.reserve(found.size());
  for (std::optional<ReadThing>& one : found) {
    if (one) {
      read.push_back(*std::move(one));
    }
  }
  return read;
}

}  // namespace

MadeNames ReadMadeNames(std::string_view language) {
  MadeNames names;
  for (const assets::MadeText& texts : assets::MadeTexts()) {
    if (!texts.added) {
      continue;
    }
    std::vector<assets::TextLine> lines;
    texts.fill(language.empty() ? kUsualLanguage : language, lines);
    const auto name = std::ranges::find_if(lines, [](const assets::TextLine& line) { return line.key.ends_with(kNameKeyEnd); });
    names.push_back({.texts = texts.name, .name = name != lines.end() ? name->text : std::string(), .like = texts.like});
  }
  return names;
}

MadeThings FindMadeThings() {
  MadeThings made;
  const auto add = [&made](int32_t tag, const std::string& path) {
    if (tag != tags::kNoTag) {
      made.emplace(tag, path);
    }
  };
  // A species' tag is its mod's namespace and the name its asset gives it (things/thing_maker.h, TagFor).
  for (const fabric::content::GameAsset& asset : fabric::content::GameAssets(pinatas::kPinataType)) {
    if (const fabric::ModInfo* const mod = fabric::FindLoadedMod(asset.mod)) {
      add(tags::Find(mod->name_space + ":" + pinatas::ReadPinata(asset).tag), asset.path);
    }
  }
  for (const fabric::content::GameAsset& asset : fabric::content::GameAssets(items::kItemType)) {
    add(items::TagOf(asset.path), asset.path);
  }
  for (const std::string& path : fabric::content::ClassPaths()) {
    add(items::TagOf(path), path);
  }
  return made;
}

std::vector<TaggedThing> ReadThings(std::string_view language, const MadeNames& made, const MadeThings& made_of, const std::atomic<bool>& stopping) {
  std::vector<ReadThing> read = ReadEach(AllNames(language, made), stopping);
  std::map<std::pair<std::string, std::string>, int> alike;  // how many of a folder have a name
  for (const ReadThing& one : read) {
    ++alike[{one.tagged.thing.path, one.tagged.thing.name}];
  }
  std::vector<TaggedThing> things;
  std::set<std::string> taken;
  for (ReadThing& one : read) {
    Thing& thing = one.tagged.thing;
    if (const auto asset = made_of.find(one.tagged.tag); asset != made_of.end()) {
      thing.asset = asset->second;
    }
    if (alike[{thing.path, thing.name}] > 1) {
      thing.name += " (" + one.short_name + ")";
    }
    thing.path += "/" + thing.name;
    if (!taken.insert(thing.path).second) {
      thing.path += " " + std::to_string(one.tagged.tag);
    }
    things.push_back(std::move(one.tagged));
  }
  std::sort(things.begin(), things.end(), [](const TaggedThing& a, const TaggedThing& b) { return a.thing.path < b.thing.path; });
  return things;
}

}  // namespace detip::native::modding::ui

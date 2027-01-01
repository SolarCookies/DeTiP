#include "game/modding/pinatas/pinata_home.h"

#include <array>
#include <format>
#include <optional>
#include <vector>

#include "assets/asset_made.h"
#include "game/modding/items/item_register.h"
#include "game/modding/pinatas/pinata_register.h"
#include "game/modding/things/thing_class.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/home_sites.h"
#include "game/tags/tags.h"

namespace detip::native::modding::pinatas {

namespace {

using json = nlohmann::json;
using things::StatsRecord;

constexpr std::string_view kPlainSpecies = "worm";  // the Whirlm: its home is the cheapest there is, and any garden can have it
constexpr int32_t kTagClassEgg = 12;
constexpr std::string_view kHomeTag = "mateData.homeTag";
constexpr std::string_view kEggTag = "mateData.eggTag";
constexpr std::string_view kMaze = "mateData.miniGameData";
constexpr std::string_view kDance = "mateAid";
constexpr std::string_view kDanceRoom = "actorCommon.assetFilters.mateHouseScriptAid";
constexpr std::string_view kInside = "viewInteriorAid";
constexpr std::array<std::string_view, 3> kRomance = {"mateData", kDance, kDanceRoom};

std::optional<StatsRecord> RecordOf(int32_t tag) {
  std::string why;
  StatsRecord record;
  if (tag == tags::kNoTag || !things::HasRecord(tag) || !record.Read(assets::ReadAsset(things::StatsAssetOf(tag), &why).Text(), &why)) {
    return std::nullopt;
  }
  return record;
}

int32_t TagIn(const StatsRecord& record, std::string_view path) {
  const json tag = record.Get(path);
  return tag.is_number_integer() && tag.get<int32_t>() > tags::kNullTag ? tag.get<int32_t>() : tags::kNoTag;
}

bool Romances(const StatsRecord& record) {
  const bool raises = TagIn(record, kHomeTag) != tags::kNoTag && TagIn(record, kEggTag) != tags::kNoTag;
  return raises && assets::HasAsset(record.Text(kMaze)) && assets::HasAsset(record.Text(kDance)) && assets::HasAsset(record.Text(kDanceRoom));
}

int32_t PlainSpecies() {
  return things::GameTagNamed(things::kClassAnimal, kPlainSpecies);
}

int32_t HomeClass() {
  return things::ClassOfTagName(tags::kHomePrefix)->tagClass;
}

// Whether pinatas live in a home, which has an inside then. The sheds, the mine and the like have none.
bool IsLivedIn(int32_t home) {
  const std::optional<StatsRecord> record = RecordOf(home);
  return record && assets::HasAsset(record->Text(kInside));
}

int32_t ClassOfTag(int32_t tag) {
  return tag != tags::kNoTag ? tags::Info(tag).tagClass : support::kTagClassNone;
}

// A tag of a class by a file's name for it, whole or short. kNoTag for none.
int32_t NamedOfClass(int32_t tagClass, std::string_view name) {
  if (const int32_t tag = things::GameTagNamed(tagClass, name); tag != tags::kNoTag) {
    return tag;
  }
  const int32_t tag = things::TagNamed(name);
  return ClassOfTag(tag) == tagClass ? tag : tags::kNoTag;
}

// The home a species lives in, asked of its file for a mod's. `asked` are the species on the way here.
int32_t HomeOfSpecies(int32_t species, std::vector<int32_t>& asked, std::string* why);

int32_t FindHome(std::string_view name, std::vector<int32_t>& asked, std::string* why) {
  if (const int32_t home = NamedOfClass(HomeClass(), name); home != tags::kNoTag && things::HasRecord(home)) {
    if (!IsLivedIn(home)) {
      *why = std::format("home \"{}\" is no home pinatas live in", name);
      return tags::kNoTag;
    }
    return home;
  }
  if (const int32_t species = NamedOfClass(things::kClassAnimal, name); species != tags::kNoTag) {
    return HomeOfSpecies(species, asked, why);
  }
  *why = std::format("home \"{}\" is no home and no species with one{}", name, things::DidYouMean(things::WithoutPrefix(name, tags::kHomePrefix), things::GameNamesOf(HomeClass())));
  return tags::kNoTag;
}

int32_t HomeOfSpecies(int32_t species, std::vector<int32_t>& asked, std::string* why) {
  const Pinata* const pinata = species >= tags::kFirstModTag ? PinataOf(species) : nullptr;
  if (pinata == nullptr) {
    const int32_t home = GameHomeOf(species);
    if (home == tags::kNoTag) {
      *why = std::format("home \"{}\" is a species without a home", tags::Info(species).key);
    }
    return home;
  }
  if (pinata->home.empty()) {
    return GameHomeOf(pinata->base != tags::kNoTag ? pinata->base : RomanceLender(BodyOf(species)));
  }
  for (const int32_t other : asked) {
    if (other == species) {
      *why = std::format("home \"{}\" names a species that lives where this one does", tags::Info(species).key);
      return tags::kNoTag;
    }
  }
  asked.push_back(species);
  return FindHome(pinata->home, asked, why);
}

}  // namespace

int32_t HomeNamed(std::string_view name, std::string* why) {
  std::vector<int32_t> asked;
  return FindHome(name, asked, why);
}

int32_t RomanceLender(int32_t body) {
  const std::optional<StatsRecord> record = RecordOf(body);
  return record && Romances(*record) ? body : PlainSpecies();
}

int32_t GameHomeOf(int32_t species) {
  const std::optional<StatsRecord> record = RecordOf(species);
  return record ? TagIn(*record, kHomeTag) : tags::kNoTag;
}

void TakeRomance(int32_t lender, StatsRecord& record) {
  if (const std::optional<StatsRecord> from = RecordOf(lender)) {
    for (const std::string_view part : kRomance) {
      record.Put(part, from->Get(part));
    }
  }
}

json HomeSteps(int32_t home) {
  return json::array({{{"step", "Target"}, {"tag", tags::Info(home).key}}});
}

json RomanceSteps(int32_t home) {
  return json::array({{{"step", "GardenHas"}, {"count", 1}, {"group", things::OwnGroupOf(home)}}, {{"step", "And"}}, {{"step", "Room"}}});
}

int32_t EggNamed(std::string_view name, std::string* why) {
  if (const int32_t egg = things::GameTagNamed(kTagClassEgg, name); egg != tags::kNoTag && things::HasRecord(egg)) {
    return egg;
  }
  const int32_t species = things::GameTagNamed(things::kClassAnimal, name);
  if (species == tags::kNoTag) {
    *why = std::format("egg \"{}\" is no species of the game and no egg{}", name, things::DidYouMean(name, things::GameNamesOf(things::kClassAnimal)));
    return tags::kNoTag;
  }
  const std::optional<StatsRecord> record = RecordOf(species);
  const int32_t egg = record ? TagIn(*record, kEggTag) : tags::kNoTag;
  if (egg == tags::kNoTag) {
    *why = std::format("egg \"{}\" is a species without an egg", name);
  }
  return egg;
}

std::string MazeOfSpecies(std::string_view name, std::string* why) {
  const int32_t species = things::GameTagNamed(things::kClassAnimal, name);
  const std::optional<StatsRecord> record = RecordOf(species);
  std::string maze = record ? record->Text(kMaze) : std::string();
  if (species == tags::kNoTag) {
    *why = std::format("romance_maze \"{}\" is no species of the game{}", name, things::DidYouMean(name, things::GameNamesOf(things::kClassAnimal)));
  } else if (maze.empty()) {
    *why = std::format("romance_maze \"{}\" is a species without a maze", name);
  }
  return maze;
}

std::string HomeName(int32_t home) {
  return home >= tags::kFirstModTag ? tags::Info(home).key : support::supportPinataTagName(home);
}

}  // namespace detip::native::modding::pinatas

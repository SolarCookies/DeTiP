#include "game/modding/pinatas/pinata_register.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "fabric/content/content.h"
#include "fabric/content/localisation.h"
#include "game/asset/asset_pending.h"
#include "game/modding/mazes/mazes.h"
#include "game/modding/modding_pictures.h"
#include "game/modding/pinatas/pinata_asset.h"
#include "game/modding/pinatas/pinata_awards.h"
#include "game/modding/pinatas/pinata_home.h"
#include "game/modding/pinatas/pinata_lines.h"
#include "game/modding/pinatas/pinata_requirements.h"
#include "game/modding/things/thing_maker.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"

namespace detip::native::modding::pinatas {

namespace {

using json = nlohmann::json;
using things::BytesOf;
using things::Lowered;

constexpr std::string_view kRequirementType = "TiP/Requirement";
constexpr std::string_view kSpeciesPrefix = "animal_";
constexpr std::string_view kLinesPrefix = "aid_loctext_pinata_text_reqspinata_actor_animal_";
constexpr std::string_view kRequirementsPrefix = "aid_reqspinata_pinata_actor_animal_";
constexpr std::string_view kHomeTag = "mateData.homeTag";
constexpr std::string_view kEggTag = "mateData.eggTag";
constexpr std::string_view kMaze = "mateData.miniGameData";
constexpr std::string_view kEggPicture = "eggTextureAid";

// The values of a record that only a pinata's fields fill.
constexpr std::string_view kSweets = "numberSweets";  // from the common part
constexpr std::string_view kEvolutionTag = "evolutionTag";
constexpr std::array<std::string_view, 3> kVariantPrices = {"evolve.variant1BasicCost", "evolve.variant2BasicCost", "evolve.variant3BasicCost"};

// A species with its tag's key.
struct Entry {
  Pinata pinata;
  std::string key;
  int32_t body = tags::kNoTag;  // the species of the game whose body it has
};

std::vector<Entry>& Entries() {
  static std::vector<Entry> entries;
  return entries;
}

const Entry* EntryOf(int32_t tag) {
  const auto found = std::ranges::find(Entries(), tags::Info(tag).key, &Entry::key);
  return found != Entries().end() ? &*found : nullptr;
}

// A species of the game as its assets are named after it, "worm".
std::string AssetNameOf(int32_t species) {
  return Lowered(support::supportPinataTagName(species)).substr(kSpeciesPrefix.size());
}

class Maker : public things::ThingMaker {
 public:
  Maker(const Pinata& pinata, int32_t tag) : ThingMaker(pinata, tag), pinata_(pinata) {}

  // Its record as far as its body. The rest may ask for another species', which has to be there by then: they share homes.
  bool MakeBody() {
    if (!StartRecord()) {
      return false;
    }
    CheckGroupNames();
    MakeOwnGroup();
    MakeModel();
    return true;
  }

  using ThingMaker::Body;

  void MakeRest() {
    TakeHome();
    TakeEgg();
    TakeMaze();
    MakeRequirements();
    MakeAwards();
    MakeTexts();
    PutOwnValues();
    if (MakeStats()) {
      platform::LogInfo("mods: {} is the species {} (tag {}, assets {}), {}", pinata_.path, tags::Info(tag_).key, tag_, token_, Origin());
    }
  }

 private:
  static std::string OwnGroupAsset(int32_t tag) { return tag > tags::kNullTag ? std::format("{}{}", tags::kGroupPrefix, things::OwnGroupOf(tag)) : std::string(); }

  // The home its file gives. One with a base lives with that otherwise. One without needs a romance of someone's, and a home,
  // which is said, as it is not its author's choice.
  void TakeHome() {
    if (!HasBase()) {
      TakeRomance(RomanceLender(Body()), stats_);
    }
    gameHome_ = stats_.Get(kHomeTag).get<int32_t>();
    home_ = gameHome_;
    if (!pinata_.home.empty()) {
      std::string why;
      if (const int32_t named = HomeNamed(pinata_.home, &why); named != tags::kNoTag) {
        home_ = named;
      } else {
        Warn("{}. It lives in {}", why, HomeName(home_));
      }
    } else if (!HasBase()) {
      Warn("it has no \"home\", and no \"base\" to have one from: it shares {}", HomeName(home_));
    }
    stats_.Put(kHomeTag, home_);
  }

  // The egg its file gives, with the egg's own picture or one of the author's. Without one it is the egg its record has, in the
  // colours of its own model when it has one.
  void TakeEgg() {
    std::string picture = PatternOfModel();
    std::string why;
    if (pinata_.egg.contains('/')) {
      if (std::string own = GameTextureOf(pinata_.egg, &why); !own.empty()) {
        picture = std::move(own);
      } else {
        Warn("egg has another's pattern: {}", why);
      }
    } else if (!pinata_.egg.empty()) {
      if (const int32_t egg = EggNamed(pinata_.egg, &why); egg != tags::kNoTag) {
        stats_.Put(kEggTag, egg);
        picture.clear();
      } else {
        Warn("{}", why);
      }
    }
    stats_.Put(kEggPicture, picture);
  }

  // The egg's picture that was made with its own model (models/model_maker.cpp), empty for none.
  std::string PatternOfModel() const {
    std::string pattern = std::format("aid_texture_pinata_avatar_egg_{}_light", stats_.CommonText(things::kAssetModel));
    return !pinata_.ownModel.empty() && assets::HasAsset(pattern) ? pattern : std::string();
  }

  // The maze its file gives: that of a species of the game, or one of a mod's.
  void TakeMaze() {
    if (pinata_.maze.empty()) {
      return;
    }
    std::string why = std::format("{} is no Romance Maze asset that is loaded", pinata_.maze);
    const std::string maze = pinata_.maze.contains('/') ? mazes::MazeAt(pinata_.maze) : MazeOfSpecies(pinata_.maze, &why);
    if (maze.empty()) {
      Warn("{}. It has the one it would have without", why);
      return;
    }
    stats_.Put(kMaze, maze);
  }

  // The steps the asset gives for a requirement, those of the Requirement asset it names; null with *why.
  json StepsOf(const json& given, std::string* why) const {
    if (!given.is_string()) {
      return given;
    }
    const std::string path = given.get<std::string>();
    const std::vector<fabric::content::GameAsset> assets = fabric::content::GameAssets(kRequirementType);
    const auto asset = std::ranges::find_if(assets, [&path](const fabric::content::GameAsset& each) { return Lowered(each.path) == Lowered(path); });
    const json steps = asset != assets.end() ? json::parse(asset->json, nullptr, false).value("steps", json()) : json();
    if (steps.is_null()) {
      *why = std::format("{} is no Requirement asset that is loaded", path);
      return {};
    }
    if (const std::vector<std::string> problems = StepProblems(steps); !problems.empty()) {
      *why = std::format("{}: {}", path, problems.front());
      return {};
    }
    return steps;
  }

  // Where a requirement's words are, for translating them.
  std::string WordsKey(int32_t index, const json& given) const {
    if (given.is_string()) {
      return fabric::content::TextKey(given.get<std::string>(), "steps");
    }
    return fabric::content::FieldKey(fabric::content::TextKey(pinata_.path, "requirements"), RequirementNames()[static_cast<size_t>(index)]);
  }

  void MakeLines(int32_t index, const json& steps, const json& program, const json& given) const {
    const char* const requirement = support::supportPinataReqName(static_cast<uint32_t>(index));
    if (!ShowsLines(requirement)) {
      return;
    }
    std::vector<LineSource> lines = LinesOf(steps, program, WordsKey(index, given));
    for (const LineSource& line : lines) {
      if (!line.HasWords()) {
        Warn("requirements \"{}\": the game has no words for its line {}. Give the step a \"text\"", RequirementNames()[static_cast<size_t>(index)], line.key);
      }
    }
    const auto fill = [lines = std::move(lines)](std::string_view language, std::vector<assets::TextLine>& texts) { texts = WordsOf(lines, language); };
    if (std::string why; !assets::MakeTexts(std::format("{}{}_{}", kLinesPrefix, token_, requirement), {}, fill, &why)) {
      Error("{}", why);
    }
  }

  void AddProgram(int32_t index, const json& given, std::map<std::string, json>& programs) const {
    std::string why;
    const json steps = StepsOf(given, &why);
    const std::optional<json> program = steps.is_null() ? std::nullopt : ProgramOfSteps(steps, &why);
    if (!program) {
      Warn("requirements \"{}\" is left out: {}", RequirementNames()[static_cast<size_t>(index)], why);
      return;
    }
    programs[support::supportPinataReqName(static_cast<uint32_t>(index))] = *program;
    MakeLines(index, steps, *program, given);
  }

  // The programs the asset gives, by the game's name for each requirement ("enter").
  std::map<std::string, json> GivenPrograms() const {
    std::map<std::string, json> programs;
    for (const auto& [index, given] : pinata_.requirements) {
      AddProgram(index, given, programs);
    }
    for (const auto& [index, foods] : pinata_.diet) {
      std::string why;
      const std::optional<json> program = ProgramOfFoods(foods, &why);
      if (!program) {
        Warn("diet \"{}\" is left out: {}", RequirementNames()[static_cast<size_t>(index)], why);
        continue;
      }
      programs[support::supportPinataReqName(static_cast<uint32_t>(index))] = *program;
    }
    return programs;
  }

  // The base's programs, about the new species, for the requirements the asset gives none for.
  void AddBasePrograms(std::map<std::string, json>& programs) const {
    const std::string filter = stats_.CommonText(things::kRequirementsFilter);
    const std::string prefix = filter.substr(0, filter.find('*'));
    const Species species{.base = pinata_.base, .tag = tag_, .baseGroup = OwnGroupAsset(pinata_.base), .group = OwnGroupAsset(tag_), .baseHome = gameHome_, .home = home_, .baseHomeGroup = OwnGroupAsset(gameHome_), .homeGroup = OwnGroupAsset(home_)};
    for (uint32_t i = 0; i < assets::IndexGetInstalledCount(); ++i) {
      const std::string_view name = assets::IndexGetName(i);
      if (prefix.empty() || !name.starts_with(prefix) || programs.contains(std::string(name.substr(prefix.size())))) {
        continue;
      }
      std::string why;
      json program = json::parse(assets::ReadAsset(name, &why).Text(), nullptr, false);
      if (!program.is_object() || !program.contains("entries")) {
        Warn("it has no {}: {}", name, why);
        continue;
      }
      AskAbout(species, program);
      const std::string requirement(name.substr(prefix.size()));
      if (home_ != gameHome_) {
        MakeHomeLines(requirement, program);
      }
      programs[requirement] = std::move(program);
    }
  }

  // The base's lines of a requirement with those on its home about the new one, for a requirement that has any.
  void MakeHomeLines(const std::string& requirement, const json& program) const {
    std::vector<LineSource> lines = HomeLinesOf(program, OwnGroupAsset(home_));
    if (lines.empty()) {
      return;
    }
    const std::string base = std::format("{}{}_{}", kLinesPrefix, AssetNameOf(pinata_.base), requirement);
    const auto fill = [lines = std::move(lines)](std::string_view language, std::vector<assets::TextLine>& texts) {
      for (assets::TextLine& own : WordsOf(lines, language)) {
        std::erase_if(texts, [&own](const assets::TextLine& text) { return text.key == own.key; });
        texts.push_back(std::move(own));
      }
    };
    if (std::string why; !assets::MakeTexts(std::format("{}{}_{}", kLinesPrefix, token_, requirement), assets::HasAsset(base) ? base : std::string(), fill, &why)) {
      Error("{}", why);
    }
  }

  // Without a base it has the asset's own alone, and what a home takes. The game takes a requirement that is not there for one
  // that is met, or for a food nothing eats, as 22 of its own species have no diet.
  void AddHomePrograms(std::map<std::string, json>& programs) const {
    const int32_t home = RequirementNamed("Home");
    if (!pinata_.requirements.contains(home)) {
      AddProgram(home, HomeSteps(home_), programs);
    }
    if (const int32_t romance = RequirementNamed("Romance"); !HasBase() && !pinata_.requirements.contains(romance)) {
      AddProgram(romance, RomanceSteps(home_), programs);
    }
  }

  // A program for each requirement it has.
  void MakeRequirements() {
    std::map<std::string, json> programs = GivenPrograms();
    if (HasBase()) {
      AddBasePrograms(programs);
    } else {
      AddHomePrograms(programs);
    }
    for (auto& [requirement, program] : programs) {
      const std::string name = std::format("{}{}_{}", kRequirementsPrefix, token_, requirement);
      program["asset"] = name;
      program.erase("aid");
      MakeAsset(name, BytesOf(program.dump()));
    }
    stats_.PutCommon(things::kRequirementsFilter, std::format("{}{}_*", kRequirementsPrefix, token_));
  }

  // The awards of its base, or without one of the species whose body it has, for itself. One for a variant is for a species that
  // has a way to become that variant.
  void MakeAwards() const {
    const int32_t like = HasBase() ? pinata_.base : Body();
    const Species species{.base = like, .tag = tag_, .baseGroup = OwnGroupAsset(like), .group = OwnGroupAsset(tag_)};
    for (const GameAward& award : AwardsOf(like)) {
      if (award.what.starts_with("variant") && !assets::HasAsset(std::format("{}{}_{}", kRequirementsPrefix, token_, award.what))) {
        continue;
      }
      std::string why;
      json program = json::parse(assets::ReadAsset(award.asset, &why).Text(), nullptr, false);
      if (!program.is_object() || !program.contains("entries")) {
        Warn("it has no award like {}: {}", award.asset, why);
        continue;
      }
      AskAbout(species, program);
      const std::string name = AwardAssetOf(award, token_);
      program["asset"] = name;
      program.erase("aid");
      MakeAsset(name, BytesOf(program.dump()));
    }
    const auto named = pinata_.texts.find("name");
    const std::string name = named != pinata_.texts.end() ? named->second : std::string();
    const std::string where = fabric::content::FieldKey(fabric::content::TextKey(pinata_.path, "texts"), "name");
    for (const std::string_view texts : kAwardTexts) {
      assets::ChangeTexts(texts, [like, token = token_, name, where](std::string_view language, std::vector<assets::TextLine>& lines) {
        AddAwardWords(language, like, token, name.empty() ? name : fabric::content::TranslateTo(language, where, name), lines);
      });
    }
  }

  void PutOwnValues() {
    stats_.Put(kEvolutionTag, tags::kNullTag);  // evolving would turn it into the game's own species
    if (pinata_.sweets) {
      stats_.PutCommon(kSweets, *pinata_.sweets);
    }
    for (size_t i = 0; pinata_.variantPrice && i < kVariantPrices.size(); ++i) {
      stats_.Put(kVariantPrices[i], (*pinata_.variantPrice)[i]);
    }
  }

  const Pinata& pinata_;
  int32_t gameHome_ = tags::kNoTag;  // its base's home, or the one it would share without a base
  int32_t home_ = tags::kNoTag;
};

}  // namespace

void AddTags(std::vector<tags::ModTag>& tags) {
  for (const fabric::content::GameAsset& asset : fabric::content::GameAssets(kPinataType)) {
    Pinata pinata = ReadPinata(asset);
    std::optional<tags::ModTag> tag = things::TagFor(pinata);
    if (!tag) {
      continue;
    }
    const bool hasBase = pinata.base != tags::kNoTag;
    tag->sour = hasBase && tags::IsSour(pinata.base);
    tag->region = pinata.region.value_or(hasBase ? tags::RegionOf(pinata.base) : tags::Region::kMain);
    Entries().push_back({std::move(pinata), tag->key});
    tags.push_back(*std::move(tag));
  }
}

void MakeAssets() {
  std::vector<Maker> makers;
  for (Entry& entry : Entries()) {
    const int32_t tag = tags::Find(entry.key);
    if (Maker maker(entry.pinata, tag); tag != tags::kNoTag && maker.MakeBody()) {
      entry.body = maker.Body();
      makers.push_back(std::move(maker));
    }
  }
  for (Maker& maker : makers) {
    maker.MakeRest();
  }
}

const Pinata* PinataOf(int32_t tag) {
  const Entry* const entry = EntryOf(tag);
  return entry != nullptr ? &entry->pinata : nullptr;
}

int32_t BodyOf(int32_t species) {
  const Entry* const entry = EntryOf(species);
  return entry != nullptr ? entry->body : tags::kNoTag;
}

}  // namespace detip::native::modding::pinatas

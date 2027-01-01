#include "game/modding/worlds/mod_worlds.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <map>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "fabric/content/content.h"
#include "fabric/content/localisation.h"
#include "fabric/names.h"
#include "fabric/report.h"
#include "game/app/app_scene_types.h"
#include "game/app/app_trap_areas.h"
#include "game/astar/astar_support.h"
#include "game/astar/astar_types.h"
#include "game/game_event/game_event_send.h"
#include "game/modding/modding_species.h"
#include "game/modding/modding_world.h"
#include "game/modding/models/models.h"
#include "game/modding/things/thing_maker.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/worlds/level_kinds.h"
#include "game/modding/worlds/level_load.h"
#include "game/modding/worlds/world_traps.h"
#include "game/modding/worlds/world_visitors.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_system.h"
#include "platform/platform_log.h"

namespace detip::native::modding::worlds {

namespace {

using json = nlohmann::json;

// The game's signposts to its two areas: a world's is made from that of the area it is like.
constexpr int32_t kSignToArctic = 2168;
constexpr int32_t kSignToDesert = 2169;
constexpr std::string_view kSignPrefix = "ZZSignpost_";
constexpr std::string_view kSignScript = "subGardenScriptAid";
constexpr std::string_view kSignScene = "threadId";

// The names of the made assets, each with the world's token. The game takes what a level is from its script's name, where a
// "garden" would have it clear the player's own (app_scene_pinata.cpp).
constexpr std::string_view kScriptName = "aid_script_pinata_modworld_{}";
constexpr std::string_view kMarkersName = "aid_marker_pinata_modworld_{}";
constexpr std::string_view kQuestionName = "aid_pip_pinata_modworld_{}";
constexpr std::string_view kQuestionTexts = "aid_loctext_pinata_text_pip_modworld_{}";
constexpr std::string_view kCommandsName = "aid_loctext_pinata_text_commands_modworld_{}";

constexpr std::string_view kNobodyName = "aid_pip_pinata_modworld_{}_nobody";
constexpr std::string_view kNobodyTexts = "aid_loctext_pinata_text_pip_modworld_{}_nobody";

// The game's question at the Dessert Desert's sign and the words of that sign's buttons, which a world's start from.
constexpr std::string_view kQuestionLike = "aid_pip_pinata_confirmation_signpost_followdesert";
constexpr std::string_view kQuestionTextsLike = "aid_loctext_pinata_text_pip_confirmation_signpost_followdesert";
constexpr std::string_view kQuestionLine = "pip__0";
constexpr std::string_view kCommandsLike = "aid_loctext_pinata_text_commands_avatar_zzsignpost_desert_selected";
constexpr std::string_view kCommandsLine = "commands__Signpost_Follow";

// Who says that nobody comes: whoever asks at a signpost, which is nobody seen.
constexpr uint32_t kSaidByNobody = 383;

// A backdrop of a mod's own is a model of this kind.
constexpr std::string_view kBackdropKind = "pinata_background_garden";

std::vector<ModWorld>& Worlds() {
  static std::vector<ModWorld> worlds;
  return worlds;
}

template <typename... A>
void Warn(const ModWorld& world, std::format_string<A...> format, A&&... args) {
  fabric::Warn(world.mod, world.path, format, std::forward<A>(args)...);
}

std::string Named(std::string_view format, std::string_view token) {
  return std::vformat(format, std::make_format_args(token));
}

// What a world's made assets are named with: its path's hash, as two mods' worlds can have one name.
std::string TokenOf(std::string_view path) {
  constexpr uint32_t kFnvStart = 2166136261u;
  constexpr uint32_t kFnvPrime = 16777619u;
  uint32_t hash = kFnvStart;
  for (const char c : fabric::Lower(path)) {
    hash = (hash ^ static_cast<uint8_t>(c)) * kFnvPrime;
  }
  return std::format("{:08x}", hash);
}

std::string_view FileName(std::string_view path) {
  return path.substr(path.rfind('/') + 1);
}

// The name of a world's sign after its class's: the letters and digits of the world's.
std::string SignName(std::string_view path) {
  std::string name;
  for (const char c : FileName(path)) {
    if (std::isalnum(static_cast<unsigned char>(c)) != 0 && name.size() < things::kLongestName) {
      name += c;
    }
  }
  return name.empty() ? TokenOf(path) : name;
}

std::optional<ModWorld> Take(const fabric::content::LoadedWorld& loaded) {
  ModWorld world{.path = loaded.path, .mod = loaded.mod};
  if (loaded.built_on.empty()) {
    return std::nullopt;  // its author has been told
  }
  world.from = GameLevelOf(loaded.built_on.back());
  if (world.from == nullptr) {
    Warn(world, "it can't be entered: a level can't be made from {}", loaded.built_on.back());
    return std::nullopt;
  }
  std::vector<std::string> problems;
  world.file = ReadWorldFile(loaded.json, problems);
  for (const std::string& problem : problems) {
    Warn(world, "{}", problem);
  }
  world.title = world.file.title.empty() ? std::string(FileName(world.path)) : world.file.title;
  world.weather = world.file.weather.empty() ? world.from : GameLevelOf(world.file.weather);
  if (world.weather == nullptr) {
    Warn(world, "weather \"{}\" is no world of the game's with one of its own, so it has that of {}", world.file.weather, world.from->world);
    world.weather = world.from;
  }
  const std::string token = TokenOf(world.path);
  world.script = Named(kScriptName, token);
  world.markers = Named(kMarkersName, token);
  world.question = Named(kQuestionName, token);
  world.commands = Named(kCommandsName, token);
  return world;
}

things::Thing SignOf(const ModWorld& world) {
  const int32_t like = world.from->like == app::kAppSceneIdPinarctic ? kSignToArctic : kSignToDesert;
  things::Thing sign{.path = world.path, .mod = world.mod, .tag = std::format("{}{}", kSignPrefix, SignName(world.path)), .tagClass = tags::Info(like).tagClass, .base = like};
  sign.texts = {{"name", world.title}};
  if (!world.file.about.empty()) {
    sign.texts.emplace("info", world.file.about);
  }
  return sign;
}

// The sign's assets as any thing's, with its record leading to the world.
class SignMaker : public things::ThingMaker {
 public:
  SignMaker(const things::Thing& sign, int32_t tag) : ThingMaker(sign, tag) {}

  void Make(const ModWorld& world) {
    if (!StartRecord()) {
      return;
    }
    MakeTexts();
    stats_.Put(kSignScript, world.script);
    stats_.Put(kSignScene, world.sceneId);
    MakeStats();
  }
};

bool MakeAsset(const ModWorld& world, const std::string& name, const json& file) {
  std::string why;
  if (assets::MakeAsset(name, things::BytesOf(file.dump()), &why)) {
    return true;
  }
  Warn(world, "it can't be entered: {}", why);
  return false;
}

json ReadJson(std::string_view name) {
  std::string why;
  return json::parse(assets::ReadAsset(name, &why).Text(), nullptr, false);
}

// The whole name of the model a world has for its backdrop, empty for that of the world it is made from.
std::string BackdropOf(const ModWorld& world) {
  const std::string& name = world.file.backdrop;
  if (name.empty()) {
    return {};
  }
  std::string why;
  if (models::IsModelPath(name)) {
    if (const std::optional<models::MadeModel> made = models::MakeModelOf(name, kBackdropKind, &why)) {
      return made->asset;
    }
    Warn(world, "backdrop: it has that of {}: {}", world.from->world, why);
    return {};
  }
  const std::string asset = name.starts_with("aid_") ? name : std::format("aid_model_{}", name);
  if (assets::HasAsset(asset)) {
    return asset;
  }
  Warn(world, "backdrop: it has that of {}, as the game has no model \"{}\"", world.from->world, name);
  return {};
}

// One line of a text asset of the game's said in the world's own words.
void MakeLine(const ModWorld& world, const std::string& name, std::string_view like, std::string_view line, std::string_view where, std::string words) {
  const auto fill = [line = std::string(line), key = fabric::content::TextKey(world.path, where), words = std::move(words)](std::string_view language, std::vector<assets::TextLine>& lines) {
    if (const auto found = std::ranges::find(lines, line, &assets::TextLine::key); found != lines.end()) {
      found->text = fabric::content::TranslateTo(language, key, words);
    }
  };
  if (std::string why; !assets::MakeTexts(name, like, fill, &why)) {
    Warn(world, "{}", why);
  }
}

// The game's question at a sign with the world's name in it.
bool MakeQuestion(const ModWorld& world) {
  const std::string texts = Named(kQuestionTexts, TokenOf(world.path));
  MakeLine(world, texts, kQuestionTextsLike, kQuestionLine, "question", std::format("Do you want to follow this signpost to {}?", world.title));
  MakeLine(world, world.commands, kCommandsLike, kCommandsLine, "visit", std::format("Visit {}", world.title));
  json file = ReadJson(kQuestionLike);
  if (!file.is_object() || !file.contains("items")) {
    Warn(world, "it can't be entered: {} can't be read", kQuestionLike);
    return false;
  }
  file["asset"] = world.question;
  file.erase("aid");
  for (json& item : file["items"]) {
    item["loc"] = texts;
  }
  return MakeAsset(world, world.question, file);
}

bool MakeLevel(const ModWorld& world) {
  std::string why;
  if (!assets::MakeAlias(world.markers, world.from->markers, &why)) {
    Warn(world, "it can't be entered: {}", why);
    return false;
  }
  const json script = MakeLevelScript(*world.from, *world.weather, {.script = world.script, .markers = world.markers, .backdrop = BackdropOf(world)}, world.file.light, ReadJson, &why);
  if (script.is_null()) {
    Warn(world, "it can't be entered: {}", why);
    return false;
  }
  return MakeAsset(world, world.script, script);
}

// The words for a player who comes while nobody can, as one of the game's pips of a single line.
void MakeNobody(ModWorld& world) {
  if (world.file.nobodyYet.empty()) {
    return;
  }
  const std::string token = TokenOf(world.path);
  const std::string texts = Named(kNobodyTexts, token);
  const std::string name = Named(kNobodyName, token);
  MakeLine(world, texts, kQuestionTextsLike, kQuestionLine, "nobody_yet", world.file.nobodyYet);
  const json line = {{"type", "Text"}, {"loc", texts}, {"wildcard", 0}, {"journalPage", 0}, {"cue", ""}, {"speaker", 0}};
  const json file = {{"asset", name}, {"items", json::array({line})}};
  std::string why;
  if (assets::MakeAsset(name, things::BytesOf(file.dump()), &why)) {
    world.nobody = name;
  } else {
    Warn(world, "nobody_yet: {}", why);
  }
}

// The species its visitors name and the baits that catch them, found among the tags.
void FindVisitors(ModWorld& world) {
  if (!world.file.visitors) {
    return;
  }
  for (WorldVisitor& visitor : *world.file.visitors) {
    for (const std::string& name : visitor.species) {
      if (const int32_t tag = SpeciesTagOf(name); tag != tags::kNoTag) {
        visitor.tags.push_back(tag);
      } else {
        Warn(world, "visitors: there is no species \"{}\"", name);
      }
    }
    for (const std::string& name : visitor.bait) {
      if (const int32_t tag = things::TagNamed(name); tag != tags::kNoTag) {
        visitor.baitTags.push_back(tag);
      } else {
        Warn(world, "visitors: there is no item \"{}\" for a bait", name);
      }
    }
  }
}

constexpr float kPlot = 160.0f;  // from the middle of the level to past the plot's fence

// Says what the garden's plot is to a pinata: how many of its places are blocked, and the grounds the others are of. A pinata
// that can't stand anywhere on it leaves as soon as it has come.
void ReportPlot(const ModWorld& world, const astar::aStarData_s& grid) {
  int32_t places = 0;
  int32_t blocked = 0;
  std::map<int32_t, int32_t> grounds;
  for (int32_t i = 0; i < grid.numberOfNodes; ++i) {
    const astar::aStarNodeData_s& node = *astar::Node(&grid, i);
    if (std::abs(node.position.x) > kPlot || std::abs(node.position.z) > kPlot) {
      continue;
    }
    ++places;
    if (astar::SolidCount(&node) != 0) {
      ++blocked;
    } else {
      ++grounds[astar::SurfaceOf(&node)];
    }
  }
  std::string list;
  for (const auto& [ground, count] : grounds) {
    list += std::format("{}{} {}", list.empty() ? "" : ", ", support::supportPinataTagName(support::supportPinataSurfaceGetTagFromType(static_cast<uint32_t>(ground))), count);
  }
  platform::LogInfo("mods: {}: of the {} places of the garden's plot {} are blocked, the others are {}", world.path, places, blocked, list.empty() ? "none" : list);
  if (blocked * 2 > places) {
    fabric::Warn(world.mod, world.path, "more than half of the garden's plot is blocked, so pinatas can't stand there: the backdrop needs a flat ground at height 0 there with nothing on it");
  }
}

// Says how much of a world's land its pinatas can find their way on. The search numbers its places in 16 bits, so of a land
// too large for that the game's grid covers the middle alone (scene/scene_astar/scene_astar_init.cpp); that has to have the
// garden's plot in it, where everything of the player's is.
void ReportSearchGrid(const ModWorld& world, const app::appScene_s& scene) {
  constexpr int32_t kMostPlaces = 32767;
  const astar::aStarData_s* const grid = scene.aStar.data;
  if (grid == nullptr || grid->type != astar::kDataTypePP) {
    fabric::Warn(world.mod, world.path, "its land has no grid to find a way on, so its pinatas can't walk");
    return;
  }
  const auto& places = *reinterpret_cast<const astar::aStarDataPP_s*>(grid);
  const float max_x = places.minBaseX + places.numberOfNodesBaseXFloat * places.nodeSize;
  const float max_z = places.minBaseZ + places.numberOfNodesBaseZFloat * places.nodeSize;
  platform::LogInfo("mods: {}: pinatas find their way from x {} to {} and z {} to {}, on {} places of at most {}", world.path, places.minBaseX, max_x, places.minBaseZ, max_z, grid->numberOfNodes, kMostPlaces);
  if (grid->numberOfNodes > kMostPlaces) {
    fabric::Warn(world.mod, world.path, "its land has {} places to walk on and the game can search {}: make the backdrop smaller", grid->numberOfNodes, kMostPlaces);
  } else if (places.minBaseX > -kPlot || places.minBaseZ > -kPlot || max_x < kPlot || max_z < kPlot) {
    fabric::Warn(world.mod, world.path, "its land is too large, or too far to one side: pinatas can't find their way on all of the garden's plot, which is at the middle of the level. Make the backdrop smaller, or as large on every side of the plot");
  }
  ReportPlot(world, *grid);
}

}  // namespace

void DeclareWorlds() {
  DeclareLevelKinds();
  DeclareWorldFile();
  DeclareWorldTraps();
}

void AddTags(std::vector<tags::ModTag>& tags) {
  std::vector<ModWorld>& worlds = Worlds();
  for (const fabric::content::LoadedWorld& loaded : fabric::content::LoadedWorlds()) {
    if (std::optional<ModWorld> world = Take(loaded)) {
      worlds.push_back(*std::move(world));
    }
  }
  std::ranges::sort(worlds, {}, [](const ModWorld& world) { return fabric::Lower(world.path); });
  std::vector<int32_t> likes;
  for (ModWorld& world : worlds) {
    world.sceneId = app::kFirstModTrapArea + static_cast<int32_t>(likes.size());
    likes.push_back(world.from->like);
    if (std::optional<tags::ModTag> tag = things::TagFor(SignOf(world))) {
      world.signKey = tag->key;
      tags.push_back(*std::move(tag));
    }
  }
  app::AddTrapAreas(likes);
}

void MakeAssets() {
  for (ModWorld& world : Worlds()) {
    FindVisitors(world);
    const int32_t tag = SignTo(world);
    if (tag == tags::kNoTag || !MakeLevel(world) || !MakeQuestion(world)) {
      world.signKey.clear();
      continue;
    }
    MakeNobody(world);
    SignMaker(SignOf(world), tag).Make(world);
    platform::LogInfo("mods: {} is the trap area {} ({}), made from {}, its signpost {} (tag {})", world.path, world.sceneId, world.title, world.from->world, world.signKey, tag);
  }
  MakePlacedModels();
}

void WorldEntered(std::string_view path) {
  const ModWorld* const world = ModWorldAt(path);
  if (world == nullptr) {
    return;
  }
  if (const app::appScene_s* const scene = CurrentScene(); scene != nullptr) {
    ReportSearchGrid(*world, *scene);
  }
  if (world->nobody.empty() || AnyoneComes(*world)) {
    return;
  }
  uint8_t aid[8] = {};
  asset::statsCommonGetStatsAidFromTag(world->nobody.c_str(), aid);
  game::gameEventSendCharacterPip(kSaidByNobody, aid, nullptr, ui::uiSystemInstGetUserIndex());
}

std::span<const ModWorld> ModWorlds() {
  return Worlds();
}

const ModWorld* ModWorldAt(std::string_view path) {
  const auto found = std::ranges::find_if(Worlds(), [path](const ModWorld& world) { return fabric::Same(world.path, path); });
  return found != Worlds().end() ? &*found : nullptr;
}

const ModWorld* ModWorldOfScene(int32_t sceneId) {
  const size_t place = static_cast<size_t>(sceneId - app::kFirstModTrapArea);
  return sceneId >= app::kFirstModTrapArea && place < Worlds().size() ? &Worlds()[place] : nullptr;
}

const ModWorld* ModWorldOfSign(int32_t tag) {
  if (tag < tags::kFirstModTag) {
    return nullptr;
  }
  const auto found = std::ranges::find(Worlds(), std::string_view(tags::Info(tag).key), [](const ModWorld& world) -> std::string_view { return world.signKey; });
  return found != Worlds().end() ? &*found : nullptr;
}

int32_t SignTo(const ModWorld& world) {
  return world.signKey.empty() ? tags::kNoTag : tags::Find(world.signKey);
}

}  // namespace detip::native::modding::worlds

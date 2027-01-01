// fabric_check: the library that loads mods (fabric, docs/native_fabric.md).
//
//   fabric_check                     small mods made here, one for each kind of asset and each way to be broken
//   fabric_check --old-mods          every mod of the folders of real old mods in the repository (exit 77, skipped, when
//                                    there are none), copied first, as nothing here may change them
//   fabric_check --load <folder>     loads the mods of one folder where they are and lists what they say
//
// Its own files go into fabric_check_work beside where it runs.

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <format>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/asset_registry.h"
#include "fabric/content/avatars.h"
#include "fabric/content/classes.h"
#include "fabric/content/content.h"
#include "fabric/content/map_edits.h"
#include "fabric/content/tables.h"
#include "fabric/content/types.h"
#include "fabric/events.h"
#include "fabric/fabric.h"
#include "fabric/lua/lua_scripts.h"
#include "fabric/names.h"
#include "fabric/report.h"
#include "fabric/settings.h"
#include "game/modding/names/names.h"
#include "game/modding/packets/packets.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_notes.h"
#include "game/modding/worlds/level_kinds.h"

using namespace detip::native::fabric;

namespace {

constexpr int kSkipped = 77;

int failures = 0;

void Check(bool passed, std::string_view what) {
  if (passed) return;
  ++failures;
  std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
}

const std::filesystem::path& WorkFolder() {
  static const std::filesystem::path folder = std::filesystem::current_path() / "fabric_check_work";
  return folder;
}

using Files = std::map<std::string, std::string>;

// A mods folder of its own holding `files`, each a path and its text.
std::filesystem::path MakeMods(const std::string& name, const Files& files) {
  const std::filesystem::path root = WorkFolder() / name;
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root);
  for (const auto& [path, text] : files) {
    std::filesystem::create_directories((root / path).parent_path());
    std::ofstream(root / path, std::ios::binary) << text;
  }
  return root;
}

// Loads a folder in place of the one before. The declarations of the last stay, as a program makes them once.
bool Load(const std::filesystem::path& root, std::string version = {}) {
  Stop();
  ClearProblems();
  return Start({.mods_dir = root, .game_version = std::move(version)});
}

bool Said(std::string_view mod, std::string_view part) {
  for (const Problem& problem : ProblemsOf(mod)) {
    if (problem.text.find(part) != std::string::npos) return true;
  }
  return false;
}

size_t Errors() {
  size_t count = 0;
  for (const Problem& problem : Problems()) count += problem.severity == Severity::kError;
  return count;
}

bool Loaded(std::string_view folder) { return FindLoadedMod(folder) != nullptr; }

content::AssetState StateOf(std::string_view path) {
  const std::optional<content::Asset> asset = content::FindAsset(path);
  Check(asset.has_value(), std::format("{} is in the registry", path));
  return asset ? asset->state : content::AssetState::kUnknown;
}

nlohmann::json JsonOf(std::string_view path) {
  const std::optional<content::GameAsset> asset = content::FindGameAsset(path);
  Check(asset.has_value(), std::format("{} loaded as an asset of its type", path));
  return asset ? nlohmann::json::parse(asset->json) : nlohmann::json::object();
}

// What the game made for the test ----------------------------------------------------------------------------

struct World {
  std::map<uint64_t, double> polish;  // what the patches make of a rock's, below 0 for a hidden one
  // The game's objects: a backing's by its avatar's id, and the ones a test puts there itself.
  std::map<uint64_t, content::Transform> places;
  bool full = false;  // no backing is made
  int attached = 0;
  int ticked = 0;
  int detached = 0;
  std::string light_colour;
  std::vector<std::string> marks;                       // each marker that came ("+Name") and went ("-Name")
  std::map<std::string, content::ComponentContext> at;  // what each was given as it attached, by its name
};

World& TheWorld() {
  static World world;
  return world;
}

void DeclareTestGame() {
  using enum content::PropertyType;
  static Namespace game("game");
  static TypeDef& rock = game.Type("Rock");
  rock.Alive([](uint64_t handle) { return TheWorld().places.contains(handle); });
  rock.Field("height", [](Object self) { return TheWorld().places.at(self.handle).position[1]; }, [](Object self, double height) { TheWorld().places.at(self.handle).position[1] = height; });
  rock.Method("lift", [](Object self, double by) { return TheWorld().places.at(self.handle).position[1] += by; });
  game.Function("twice", [](int64_t value) { return value * 2; });
  game.Function("refuse", []() -> int64_t { throw std::runtime_error("not now"); });
  game.Enum("Weather", {{"Sunny", 0}, {"Rain", 1}, {"Snow", 2}});
  game.Event("rained");

  Check(content::DeclareClass({.path = "Game/Rock", .help = "A rock", .type = "game.Rock", .properties = {{.name = "title", .type = {.type = kText}, .value = std::string("Rock")}, {.name = "weight", .type = {.type = kFloat}, .value = 1.5}}}), "a game class is declared");
  Check(!content::DeclareClass({.path = "Game/Rock"}), "a class can't be declared twice");
  Check(content::DeclareStruct({.path = "Game/Spot", .fields = {{.name = "x", .type = {.type = kInt}}, {.name = "weather", .type = {.type = kEnum, .of = "game.Weather"}, .value = std::string("Rain")}}}), "a game struct is declared");
  Check(content::DeclareBacking({.path = "Game/Place",
                                 .for_class = "Game/Rock",
                                 .make = [](const content::BackingRequest& request) { if (TheWorld().full) throw std::runtime_error("the world is full"); TheWorld().places[request.avatar] = request.at; return uint64_t{request.avatar}; },
                                 .move = [](uint64_t handle, const content::Transform& to) { TheWorld().places[handle] = to; },
                                 .remove = [](uint64_t handle) { TheWorld().places.erase(handle); },
                                 .object = [](uint64_t handle) { return Object{handle, &rock}; }}), "a backing is declared");
  Check(content::DeclareComponent({.path = "Game/Light",
                                   .properties = {{.name = "colour", .type = {.type = kString}, .value = std::string("#FFFFFF")}, {.name = "power", .type = {.type = kFloat}, .value = 1.0}},
                                   .attach = [](content::ComponentContext& context) { ++TheWorld().attached; TheWorld().light_colour = std::get<std::string>(context.properties["colour"]); },
                                   .tick = [](content::ComponentContext&) { ++TheWorld().ticked; },
                                   .detach = [](content::ComponentContext&) { ++TheWorld().detached; }}), "a component is declared");
  const auto mark = [](content::ComponentContext& context) { TheWorld().marks.push_back("+" + context.name); TheWorld().at[context.name] = context; };
  const auto unmark = [](content::ComponentContext& context) { TheWorld().marks.push_back("-" + context.name); };
  Check(content::DeclareComponent({.path = "Game/Mark", .properties = {{.name = "size", .type = {.type = kFloat}, .value = 1.0}}, .attach = mark, .detach = unmark}), "a component without an apply is declared");
  Check(content::DeclareComponent({.path = "Game/Hook", .attach = mark, .detach = unmark, .socket = [](uint32_t) { return std::optional(content::Transform{.position = {100, 0, 0}}); }}), "a component the game places is declared");
  Check(content::DeclareClass({.path = "Game/Pebble", .parent = "Game/Rock"}), "a class of the game's own objects is declared");
  Check(content::DeclareBacking({.path = "Game/Found",
                                 .for_class = "Game/Pebble",
                                 .make = [](const content::BackingRequest& request) { return uint64_t{1000} + request.avatar; },
                                 .move = [](uint64_t, const content::Transform&) {},
                                 .remove = [](uint64_t handle) { TheWorld().places.erase(handle); },
                                 .object = [](uint64_t handle) { return Object{handle, &rock}; },
                                 .of_the_game = true}), "a backing for the game's own objects is declared");
  Check(content::DeclareWorld({.path = "Game/Garden"}) && content::DeclareWorld({.path = "Game/Sea"}), "two worlds are declared");
  Check(content::DeclareMapEditKind({.path = "Game/Swap", .properties = {{.name = "model", .type = {.type = kString}}}}), "a kind of map edit is declared");
  Check(content::DeclarePatchTarget({.kind = "rock", .for_class = "Game/Rock", .keys = [] { return std::vector<std::string>{"granite", "chalk"}; }, .where = [](const Object& object, content::Transform& at) { const auto found = TheWorld().places.find(object.handle); if (found == TheWorld().places.end()) return false; at = found->second; return true; },
                                     .properties = {{.name = "polish", .type = {.type = kFloat}, .value = 1.0}, {.name = "hidden", .type = {.type = kBool}, .value = false}},
                                     .apply = [](const Object& object, const content::AvatarValues& values) { TheWorld().polish[object.handle] = std::get<double>(values.at("polish")) * (std::get<bool>(values.at("hidden")) ? -1.0 : 1.0); }}), "a patch target is declared");
  Check(content::DeclareAssetType({.path = "Game/Packet",
                                   .kind = "packet",
                                   .fields = {{.name = "title", .type = {.type = kText}},
                                              {.name = "sold", .type = {.type = kBool}, .value = false},
                                              {.name = "price", .type = {.type = kInt}, .value = int64_t{10}, .when_field = "sold", .when_values = {"true"}},
                                              {.name = "weather", .type = {.type = kEnum, .of = "game.Weather"}},
                                              {.name = "spots", .type = {.type = kStruct, .of = "Game/Spot", .container = content::Container::kArray}},
                                              {.name = "steps", .type = {.type = kJson, .container = content::Container::kArray}}},
                                   .check = [](const std::string& json) { std::vector<std::string> problems; if (nlohmann::json::parse(json).value("title", "") == "bad") problems.push_back("its title is bad"); return problems; }}), "an asset type is declared");
  Check(content::DeclareAssetType({.path = "Game/Look", .kind = "look", .fields = {{.name = "colour", .type = {.type = kString}}, {.name = "needs", .type = {.type = kString}}}, .affects_simulation = [](const std::string& json) { return !nlohmann::json::parse(json).value("needs", "").empty(); }}), "an asset type that says which assets matter is declared");
  Check(!content::DeclareAssetType({.path = "Game/Other", .kind = "texture"}), "a kind of the fabric's own can't be taken");
  content::DeclareLanguages({{"english", "English"}, {"french", "French"}}, [] { return std::string("french"); });
}

// What the game does as it makes a world and leaves it: the level's edits and the saved avatars made, each then in the
// world; and everything told it goes.
void EnterWorld(std::string_view path) {
  std::string why;
  for (const content::WorldEdit& edit : content::WorldEdits(path)) {
    if (edit.kind == content::kSpawnEdit) Check(content::SpawnAvatar({.path = edit.spawn, .at = edit.at, .values = edit.spawn_values, .world = std::string(path), .of_level = true}, &why) != 0, "a level's avatar is spawned: " + why);
  }
  for (const uint32_t id : content::AvatarsOf({})) content::AvatarEntered(id);
  content::SetWorld(path);
  content::SpawnSavedAvatars(path);
  for (const uint32_t id : content::AvatarsOf({})) content::AvatarEntered(id);
}

void LeaveWorld() {
  for (const uint32_t id : content::AvatarsOf({})) content::AvatarLeft(id, true);
  TheWorld().places.clear();
  content::SetWorld({});
}

// One mod with an asset of each kind -------------------------------------------------------------------------

Files WholeMod() {
  return {
      {"Whole/mod.toml", "name = \"The Whole\"\nversion = \"1.2\"\nnamespace = \"whole_mod\"\nlanguage = \"english\"\n"},
      {"Whole/content/Kinds.json", R"({"asset": "enum", "values": [{"name": "Small", "display": "Small one"}, {"name": "Big"}]})"},
      {"Whole/content/Size.json", R"({"asset": "struct", "fields": [{"name": "kind", "type": "enum", "of": "Whole/Kinds", "default": "Big"}, {"name": "width", "type": "float", "default": 2}]})"},
      {"Whole/content/Sizes.json", R"({"asset": "table", "row": "Whole/Size", "rows": [["first", {"width": 3}], ["second", {"kind": "Small"}]]})"},
      {"Whole/content/Rocks/Mossy.json", R"({"asset": "class", "parent": "Game/Rock", "defaults": {"title": "Mossy Rock"}, "properties": [{"name": "size", "type": "struct", "of": "Whole/Size"}],
          "components": [{"name": "Glow", "type": "Game/Light", "transform": {"position": [0, 1, 0]}, "properties": {"colour": "#00FF00"}}]})"},
      {"Whole/content/Logo.json", R"({"asset": "texture"})"},
      {"Whole/content/Logo.png", "not really a picture"},
      {"Whole/content/Town.json", R"({"asset": "mesh"})"},
      {"Whole/content/Town.glb", "not really a model"},
      {"Whole/content/Skin.json", R"({"asset": "material", "type": "Game/Fur", "values": {"colour": "#102030"}})"},
      {"Whole/content/Meadow.json", R"({"asset": "world", "base": "Game/Garden"})"},
      {"Whole/content/Edit.json", R"({"asset": "map_edit", "world": "Game/Garden", "edits": [{"name": "Rock", "kind": "Spawn", "class": "Whole/Rocks/Mossy", "transform": {"position": [4, 5, 6]}, "values": {"weight": 9.5}}, {"name": "Swap", "kind": "Game/Swap", "values": {"model": "tree"}}]})"},
      {"Whole/content/Patch.json", R"({"asset": "avatar_patch", "target": "rock", "keys": ["granite"], "components": [{"name": "Fire", "type": "Game/Light", "properties": {"colour": "#FF0000"}, "exposed": ["colour"]}]})"},
      {"Whole/content/Words.json", R"({"asset": "language", "language": "french", "texts": {"a": {"source": "Shop", "text": "Magasin"}}})"},
      {"Whole/content/Sand.json", R"({"asset": "packet", "title": "Red Sand", "sold": true, "weather": "snow", "spots": [{"x": 4}, {"x": 5, "weather": "Sunny"}], "steps": [{"go": "there"}, {"wait": 3, "then": [1, 2]}]})"},
      {"Whole/content/Plain.json", R"({"asset": "look", "colour": "#FF0000"})"},
      {"Whole/localisation/french.json", R"({"language": "french", "texts": {"Whole/Sand:title": {"source": "Red Sand", "text": "Sable rouge"}}})"},
      {"Whole/scripts/lib/util.lua", "return {name = 'util', half = function(x) return x / 2 end}"},
      {"Whole/scripts/main.lua", R"(
local util = require("lib.util")
local speed = rex.cvar.number("whole_speed", 1.5, "Whole", "How fast")
local world = rex.world_data()
frames, seconds, first = 0, 0, math.random(1000000)
order = {}
for key in pairs({alpha = 1, beta = 2, gamma = 3, delta = 4, epsilon = 5}) do order[#order + 1] = key end
rex.on("frame", function(s) frames = frames + 1; seconds = seconds + s end)
rex.on("game.rained", function(mm) world.rain = (world.rain or 0) + mm end)
rex.after(1.0, function() later = true end)
rex.on("report", function()
  local refused = select(2, pcall(game.refuse))
  rex.info(string.format("REPORT %d %.2f %s %s %s %s %s", frames, seconds, tostring(later), util.half(8), game.twice(21), tostring(refused):find("not now") and "refused" or "?", table.concat(order, "")))
  rex.info("RANDOM " .. first)
end)
)"},
  };
}

// The text of the first thing said starting with `start`.
struct Listener {
  std::vector<std::string> lines;
  Listener() {
    SetReportSink([this](const Problem& problem) { lines.push_back(problem.text); });
  }
  ~Listener() { SetReportSink({}); }
  std::string Find(std::string_view start) const {
    for (const std::string& line : lines) {
      if (line.starts_with(start)) return line;
    }
    return {};
  }
};

// What patches change of the game's objects themselves, two mods' on the same ones.
void CheckPatchValues() {
  const std::filesystem::path root = MakeMods("patches", {
      {"Early/content/Shine.json", R"({"asset": "avatar_patch", "target": "rock", "keys": ["granite", "Chalk"], "values": {"polish": 2, "hidden": true, "weight": 5}})"},
      {"Later/content/Shine.json", R"({"asset": "avatar_patch", "target": "rock", "keys": ["Granite"], "values": {"Polish": 7}, "components": [{"name": "Fire", "type": "Game/Light", "properties": {"colour": "#FF0000"}}]})"},
  });
  Listener said;
  Check(Load(root), "the mods with patches load");
  Check(!said.Find("a patch can't change weight").empty(), "a value the game has no such thing for is said");
  Check(!said.Find("it changes the polish of Granite, as Early/Shine does").empty(), "two patches of one value are said");
  Check(content::PatchedKeys("rock").size() == 3 && content::PatchTargetProperties("rock").size() == 2, "the patched keys and what can be changed are given");
  World& world = TheWorld();
  EnterWorld("Game/Garden");
  const Object granite{600, nullptr};
  const Object chalk{601, nullptr};
  world.places[600] = {.position = {1, 0, 0}};
  world.places[601] = {.position = {2, 0, 0}};
  content::ObjectEntered("rock", granite, {"granite"});
  content::ObjectEntered("rock", chalk, {"chalk"});
  Tick(0.1);
  Check(world.polish[600] == -7.0 && world.polish[601] == -2.0, "the later mod's value is shown over the earlier one's, and the rest of the earlier one's stays");
  content::ObjectEntered("rock", chalk, {});
  Tick(0.1);
  Check(world.polish[601] == 1.0, "an object no patch names any more is as it was");
  world.polish.clear();
  content::ObjectLeft(granite);
  Tick(0.1);
  Check(world.polish.empty(), "one that left is let be");
  LeaveWorld();
}

void CheckWholeMod() {
  const std::filesystem::path root = MakeMods("whole", WholeMod());
  Listener said;
  Check(Load(root), "the whole mod loads");
  Check(Errors() == 0, "nothing of the whole mod is an error");
  const ModInfo* mod = FindLoadedMod("whole");
  Check(mod && mod->name == "The Whole" && mod->version == "1.2" && mod->name_space == "whole_mod", "its metadata is read");
  Check(content::Assets().size() == 13, std::format("every asset is found ({} of 13)", content::Assets().size()));

  Check(content::FindEnum("Whole/Kinds") && content::FindStruct("whole/size"), "its enum and struct load, found ignoring case");
  const std::optional<nlohmann::json> row = content::TableRow("Whole/Sizes", "first");
  Check(row && (*row)["kind"] == "Big" && (*row)["width"] == 3.0, "a table's row has its struct's defaults");
  Check(content::IsA("Whole/Rocks/Mossy", "Game/Rock"), "its class comes from the game's");

  const nlohmann::json sand = JsonOf("Whole/Sand");
  Check(sand.value("title", "") == "Sable rouge", "a text shows in the player's language");
  Check(sand.value("price", 0) == 10, "a field shown by its condition has its default");
  Check(sand.value("weather", "") == "Snow", "an enum's name is read ignoring case");
  Check(sand["spots"].size() == 2 && sand["spots"][0].value("weather", "") == "Rain", "a list of structs has their defaults");
  Check(sand["steps"].size() == 2 && sand["steps"][1]["then"][1] == 2, "free JSON is kept as it is");
  Check(content::TexturePictureOf("Whole/Logo") && content::MeshModelOf("Whole/Town"), "a texture's picture and a mesh's model are found");
  Check(content::WorldBase("Whole/Meadow") == "Game/Garden", "its world is built on the game's");
  Check(StateOf("Whole/Skin") == content::AssetState::kRead, "a material is read and kept");

  // The world: its level is made with the map edit's rock and its swapped model, and the patch adopts a rock of the
  // game's.
  World& world = TheWorld();
  const std::vector<content::WorldEdit> edits = content::WorldEdits("Game/Garden");
  Check(edits.size() == 2 && edits[1].kind == "Game/Swap" && edits[1].Gives("model") && edits[1].values.contains("model"), "a world's edits are given in order, a game's kind with its values");
  Check(edits.size() == 2 && edits[0].kind == content::kSpawnEdit && edits[0].spawn == "Whole/Rocks/Mossy" && edits[0].at.position[1] == 5.0, "and an avatar's with its class and its place");
  EnterWorld("Game/Garden");
  Tick(0.5);
  const std::vector<uint32_t> rocks = content::AvatarsOf("Whole/Rocks/Mossy");
  Check(rocks.size() == 1 && content::AvatarValue(rocks[0], "weight") == nlohmann::json(9.5), "a map edit spawns its avatar with its values");
  Check(world.attached == 1 && world.light_colour == "#00FF00", "its component is attached");
  world.places[500] = {.position = {1, 2, 3}};
  const Object granite{500, nullptr};
  content::ObjectEntered("rock", granite, {"granite"});
  Tick(0.75);
  Check(world.attached == 2 && world.light_colour == "#FF0000", "a patch puts its component on the game's object");
  std::string why;
  Check(content::SetExposedValue("rock", granite, "Fire/colour", "#0000FF", &why) && world.light_colour == "#0000FF", "an exposed value is set on one object: " + why);
  content::ObjectLeft(granite);

  // The scripts.
  static const Event rained("game.rained");
  static const Event report("report");
  rained.Fire(2.5);
  report.Fire();
  Check(said.Find("REPORT").starts_with("REPORT 2 1.25 true 4.0 42 refused "), "the script ran: " + said.Find("REPORT"));
  const std::string saved = content::WorldSaveData();
  Check(saved.find("2.5") != std::string::npos, "the script's world data is saved: " + saved);
  Check(SetSetting("mods.whole_speed", int64_t{3}, &why) && GetSetting("whole_speed") == SettingValue(3.0), "a mod's setting is set by its old name too: " + why);
  Check(!SetSetting("whole_speed", std::string("fast"), &why), "a setting refuses another type");
  const uint64_t with_setting = [&] { return MakeModSet(LoadedMods()).hash; }();
  Check(with_setting != LoadedModSet().hash, "a setting's value is part of the identity");

  LeaveWorld();
  Check(content::AvatarsOf({}).empty() && world.detached == world.attached, "every avatar goes with its world, its components detached");
  Tick(0.1);
  const std::string script = said.Find("REPORT") + said.Find("RANDOM");

  // Again, as another run would.
  Listener again;
  const uint64_t first_hash = LoadedModSet().hash;
  Check(Load(root), "the whole mod loads again");
  Check(GetSetting("whole_speed") == SettingValue(3.0), "a setting is kept");
  Check(LoadedModSet().hash == with_setting && first_hash != 0, "the identity of the same mods is the same");
  Tick(0.5);
  Tick(0.75);
  report.Fire();
  Check(again.Find("REPORT") + again.Find("RANDOM") == script, "a script's random numbers and its pairs' order are the same in every run");
  content::RestoreWorldSave(saved, "Game/Garden");
  Check(content::WorldSaveData().find("2.5") != std::string::npos, "the world data comes back from a save");

  // A part changed in a save that is kept while no mod runs.
  const auto add = [](std::string_view had) { return had.empty() ? std::string("[1]") : std::string(had.substr(0, had.size() - 1)) + ",2]"; };
  const std::string once = content::WithWorldSavePart(saved, "late", add);
  const nlohmann::json twice = nlohmann::json::parse(content::WithWorldSavePart(once, "late", add));
  Check(twice["game"]["late"].dump() == "[1,2]" && twice["mods"] == nlohmann::json::parse(saved)["mods"], "a part of a kept save changes and the rest stays");
  Check(content::WithWorldSavePart({}, "late", add).find("\"late\":[1]") != std::string::npos, "a save without mods gets the part");
  Check(content::WithWorldSavePart("{broken", "late", add) == "{broken" && content::WithWorldSavePart(saved, "late", [](std::string_view) { return std::string("["); }) == saved, "what can't be read stays as it is");
}

// A garden's notes of its custom variants (game/modding/variants/variant_notes.h), kept while no mod runs.
void CheckVariantNotes() {
  namespace variants = detip::native::modding::variants;
  const std::string saved = R"({"format": 1, "avatars": [], "game": {"custom_variants": [{"id": 412, "key": -1, "session": 0, "tag": 96, "variant": "Whole/Golden"}, {"id": 7, "key": -1, "session": 0, "tag": 65, "variant": "Whole/Golden"}]}})";
  // The golden 96 leaves without a word, and one of another species that comes out of a crate is given its number.
  const variants::WearerId number{.id = 412, .key = -1, .session = 0};
  const auto unpacked = [&number](std::string_view had) {
    variants::WearerNotes notes = variants::ReadNotes(had);
    notes.Put(number, {.tag = 19, .variant = "Whole/Golden"});
    return variants::WriteNotes(notes);
  };
  const auto notes_of = [](const std::string& save) { return variants::ReadNotes(nlohmann::json::parse(save)["game"]["custom_variants"].dump()); };
  const std::string once = content::WithWorldSavePart(saved, "custom_variants", unpacked);
  const variants::WearerNotes notes = notes_of(once);
  Check(notes.wearers.size() == 2 && notes.wearers.at(number).tag == 19 && notes.wearers.at({.id = 7, .key = -1}).tag == 65, "the pinata that comes out of a crate is noted by its number, beside the others");
  Check(notes.gone.size() == 1 && notes.gone[0].tag == 96 && notes.gone[0].variant == "Whole/Golden", "the one that had the number before is kept among the gone");
  Check(notes_of(content::WithWorldSavePart(once, "custom_variants", unpacked)).gone.size() == 2, "and stays there when the number is given once more");
  // One of a loaded mod is told as it goes, so nothing of it is left behind.
  const variants::Requirement loaded;
  variants::WearerNotes told;
  told.Put(number, {.tag = 96, .variant = "Whole/Golden", .requirement = &loaded});
  told.Put(number, {.tag = 96, .variant = "Whole/Blue", .requirement = &loaded});
  Check(told.wearers.size() == 1 && told.gone.empty(), "a loaded mod's note is replaced");
  Check(variants::WriteNotes({}).empty() && variants::ReadNotes({}).Empty() && variants::ReadNotes(R"([{"id": 3}, 5, {"variant": "Whole/Golden"}])").Empty(), "no notes are no part of the save, and what names no pinata or no variant is dropped");
}

// An avatar's life, as the game tells it.
void CheckAvatars() {
  Files files = WholeMod();
  files["Whole/scripts/watch.lua"] = "rex.on('avatar_spawned', function(a) rex.info('SPAWNED ' .. tostring(rex.world_data().rain)) end)\nrex.on('avatar_removed', function(a) rex.info('REMOVED') end)";
  Listener said;
  Check(Load(MakeMods("avatars", files)), "the mod with avatars loads");
  World& world = TheWorld();
  world = {};
  std::string early;
  const auto level = [&early] { const uint32_t id = content::SpawnAvatar({.path = "Whole/Rocks/Mossy", .world = "Game/Garden", .of_level = true}, &early); content::AvatarEntered(id); content::AvatarTicked(id, 0.1); return id; };
  const uint32_t gone = level();
  Check(world.attached == 1 && world.ticked == 1 && said.Find("SPAWNED").empty(), "a level's avatar is there while its level loads, its scripts waiting");
  content::RemoveAvatar(gone);
  Check(world.detached == 1 && said.Find("REMOVED").empty(), "and hear nothing of one that goes before then");
  const uint32_t early_one = level();
  content::RestoreWorldSave(R"({"mods": {"Whole": {"rain": 7}}})", "Game/Garden");
  content::SetWorld("Game/Garden");
  Check(said.Find("SPAWNED") == "SPAWNED 7", "they start as the player enters, with what the save has for them: " + said.Find("SPAWNED"));
  content::RemoveAvatar(early_one);
  Check(said.Find("REMOVED") == "REMOVED", "and hear it go");
  world = {};
  const auto rock = [](std::string values, bool saved, std::string* why) { return content::SpawnAvatar({.path = "Whole/Rocks/Mossy", .at = {.position = {1, 2, 3}}, .values = std::move(values), .saved = saved}, why); };

  std::string why;
  const uint32_t first = rock("{\"weight\": 4}", false, &why);
  Check(first != 0 && world.attached == 0, "one that isn't in the world yet has nothing attached: " + why);
  Check(content::SetComponentValue(first, "Glow", "colour", "#123456", &why) && world.attached == 0, "and keeps what it's given till it is: " + why);
  content::AvatarEntered(first);
  Check(world.attached == 1 && world.light_colour == "#123456", "it attaches as it enters, with what it was given");
  content::AvatarEntered(first);
  Check(world.attached == 1, "it enters once");
  content::AvatarTicked(first, 0.1);
  Check(world.ticked == 1, "its components tick with it");
  content::AvatarMoved(first, {.position = {7, 8, 9}});
  Check(content::FindAvatar(first)->at.position[0] == 7.0, "it is where the game says it is");
  Check(content::MoveAvatar(first, {.position = {4, 4, 4}}, &why) && world.places[first].position[0] == 4.0, "a script moves the game's object");
  Check(content::RemoveAvatar(first) && world.detached == 1 && !world.places.contains(first), "removing it detaches it and takes the object away");
  content::AvatarLeft(first, false);
  content::AvatarTicked(first, 0.1);
  Check(world.detached == 1 && world.ticked == 1, "what the game says of it afterwards isn't heard");

  const uint32_t waiting = rock({}, false, &why);
  Check(content::RemoveAvatar(waiting) && world.attached == 1 && world.detached == 1, "one removed before it entered was never attached");
  world.full = true;
  why.clear();
  Check(rock({}, false, &why) == 0 && why == "the world is full" && content::AvatarsOf({}).empty(), "a backing that refuses says why: " + why);
  world.full = false;
  std::vector<std::string> dropped;
  const uint32_t odd = content::SpawnAvatar({.path = "Whole/Rocks/Mossy", .values = R"({"weight": 2, "wings": 1, "title": 5})"}, &why, &dropped);
  Check(odd != 0 && dropped.size() == 2 && content::AvatarValue(odd, "weight") == nlohmann::json(2.0), std::format("values that don't fit are said and the rest are used ({} of 2)", dropped.size()));
  content::RemoveAvatar(odd);

  for (int i = 0; i < 10000; ++i) {
    const uint32_t id = rock({}, false, &why);
    content::AvatarEntered(id);
    content::AvatarTicked(id, 0.1);
    content::RemoveAvatar(id);
  }
  Check(content::AvatarsOf({}).empty() && world.places.empty() && world.attached == world.detached, "ten thousand come and go and nothing is left of them");
}

// Where components hang: on the avatar, on each other, and on one the game places itself; and the game's own objects as
// avatars.
void CheckComponentTrees() {
  const Files files = {{"Tree/mod.toml", "name = \"Tree\"\n"},
                       {"Tree/content/Stone.json", R"({"asset": "class", "parent": "Game/Pebble", "components": [
                          {"name": "Arm", "type": "Game/Mark", "transform": {"position": [1, 0, 0]}, "children": [
                            {"name": "Hand", "type": "Game/Mark", "transform": {"position": [0, 2, 0]}},
                            {"name": "Hook", "type": "Game/Hook", "transform": {"position": [0, 0, 3]}, "children": [
                              {"name": "Rope", "type": "Game/Mark", "transform": {"position": [0, 4, 0]}, "children": [{"name": "Bucket", "type": "Game/Mark", "transform": {"position": [0, 5, 0]}}]}]}]}]})"}};
  Check(Load(MakeMods("tree", files)), "the mod with a tree of components loads");
  World& world = TheWorld();
  world = {};
  content::SetWorld("Game/Garden");
  std::string why;
  Check(content::ObjectOfClass("Tree/NoSuch", 7, {}, "Game/Garden", &why) == 0 && !why.empty(), "an object of no class is refused: " + why);
  world.places[7] = {.position = {10, 0, 0}};
  const uint32_t stone = content::ObjectOfClass("Tree/Stone", 7, world.places[7], "Game/Garden", &why);
  Check(stone != 0 && world.marks.empty(), "one of the game's own objects is an avatar, with nothing attached till it's in the world: " + why);
  content::AvatarEntered(stone);
  Check(world.marks == std::vector<std::string>{"+Arm", "+Hand", "+Hook", "+Rope", "+Bucket"}, "its components attach from the top down");
  const content::ComponentContext& hand = world.at["Hand"];
  const content::ComponentContext& hook = world.at["Hook"];
  const content::ComponentContext& bucket = world.at["Bucket"];
  Check(hand.object.handle == 7 && hand.on == 0 && hand.above == world.at["Arm"].id && hand.own.position[1] == 2.0 && hand.local.position[0] == 1.0 && hand.local.position[1] == 2.0 && hand.world.position[0] == 11.0, "one hangs on its avatar, the components above it counted in");
  Check(hook.on == 0 && hook.world.position[0] == 11.0 && hook.world.position[2] == 3.0, "one the game places hangs as any other till it's there");
  Check(bucket.on == hook.id && bucket.above == world.at["Rope"].id && bucket.local.position[1] == 9.0 && bucket.local.position[0] == 0.0, "and those on it hang on it");
  Check(bucket.world.position[0] == 100.0 && bucket.world.position[2] == 3.0 && bucket.world.position[1] == 9.0, "where the game puts it");
  world.marks.clear();
  Check(content::SetComponentValue(stone, "Arm", "size", 2, &why) && world.marks == std::vector<std::string>{"-Bucket", "-Rope", "-Hook", "-Hand", "-Arm", "+Arm", "+Hand", "+Hook", "+Rope", "+Bucket"}, "a value set on one without an apply attaches it and those on it again: " + why);
  Check(!content::SetAvatarSaved(stone, true), "the game saves its own objects itself");
  world.marks.clear();
  content::AvatarLeft(stone, false);
  Check(world.marks.size() == 5 && world.marks.front() == "-Bucket" && content::AvatarsOf({}).empty(), "and they go as the game says it does");
}

// Saved avatars: the world each is in, and a mod that goes and comes back.
void CheckSavedAvatars() {
  const std::filesystem::path with = MakeMods("saved_with", WholeMod());
  const std::filesystem::path without = MakeMods("saved_without", {{"Other/content/Rock.json", R"({"asset": "class", "parent": "Game/Rock"})"}});
  Check(Load(with), "the mod with saved avatars loads");
  TheWorld() = {};
  content::RestoreWorldSave({}, "Game/Garden");
  std::string why;
  const auto spawn = [&why](double x, std::string values) { return content::SpawnAvatar({.path = "Whole/Rocks/Mossy", .at = {.position = {x, 0, 0}}, .values = std::move(values), .saved = true}, &why); };
  EnterWorld("Game/Garden");
  const uint32_t level = content::AvatarsOf("Whole/Rocks/Mossy").front();
  Check(!content::SetAvatarSaved(level, true), "a level's own avatar can't be saved: its level makes it again");
  Check(spawn(10, R"({"weight": 3})") != 0 && content::SavedAvatars().size() == 1, "an avatar is saved: " + why);
  LeaveWorld();
  EnterWorld("Game/Sea");
  Check(content::AvatarsOf({}).empty(), "it isn't in another world");
  Check(spawn(20, {}) != 0, "one is saved in that world");
  // The avatars a save has, in any order.
  const auto saved = [] {
    std::multiset<std::string> records;
    for (const nlohmann::json& record : nlohmann::json::parse(content::WorldSaveData())["avatars"]) records.insert(record.dump());
    return records;
  };
  const std::multiset<std::string> both = saved();
  LeaveWorld();
  Check(both.size() == 2 && saved() == both, "a save has both wherever the player is");
  EnterWorld("Game/Garden");
  const std::vector<uint32_t> back = content::AvatarsOf("Whole/Rocks/Mossy");
  Check(back.size() == 2 && content::AvatarValue(back[1], "weight") == nlohmann::json(3.0) && content::FindAvatar(back[1])->at.position[0] == 10.0, "it's back where it was as its world is entered again, with its values");
  const std::string in_garden = content::WorldSaveData();
  LeaveWorld();

  // Without the mod, through a save of its own.
  Check(Load(without), "the mods without it load");
  TheWorld() = {};
  content::RestoreWorldSave(in_garden, "Game/Garden");
  EnterWorld("Game/Garden");
  Check(content::AvatarsOf({}).empty(), "an avatar whose mod is gone isn't made");
  const std::string kept = content::WorldSaveData();
  LeaveWorld();
  Check(nlohmann::json::parse(kept)["avatars"].size() == 2, "but both are kept in the save: " + kept);

  Check(Load(with), "the mod is back");
  TheWorld() = {};
  content::RestoreWorldSave(kept, "Game/Garden");
  EnterWorld("Game/Garden");
  Check(content::AvatarsOf({}).size() == 2, "and so is the garden's avatar");
  LeaveWorld();
  EnterWorld("Game/Sea");
  Check(content::AvatarsOf({}).size() == 1, "and the other world's");
  content::RemoveAvatar(content::AvatarsOf({}).front());
  LeaveWorld();

  // A save from before a record named its world.
  content::RestoreWorldSave(R"({"avatars": [{"class": "Whole/Rocks/Mossy", "at": {"position": [5, 0, 0]}}]})", "Game/Garden");
  EnterWorld("Game/Garden");
  Check(content::AvatarsOf({}).size() == 2, "an old save's avatar is in the world the save is of");
  LeaveWorld();
}

// The identity: what counts and what doesn't.
void CheckIdentity() {
  Files files = WholeMod();
  const auto hash = [](const Files& mods) {
    Load(MakeMods("identity", mods));
    return LoadedModSet().hash;
  };
  const uint64_t before = hash(files);
  Files same = files;
  same["Whole/content/Plain.json"] = R"({"asset": "look", "colour": "#00FF00"})";
  same["Whole/content/Logo.png"] = "another picture";
  same["Whole/localisation/french.json"] = R"({"language": "french", "texts": {}})";
  same["Whole/content/Kinds.json"] = "{\n  \"values\": [{\"display\": \"Small one\", \"name\": \"Small\"}, {\"name\": \"Big\"}],\r\n  \"asset\": \"enum\", \"help\": \"sizes\"}";
  same["Whole/scripts/lib/util.lua"] = same["Whole/scripts/lib/util.lua"];
  Check(hash(same) == before, "looks, texts, help and layout aren't part of the identity");
  Files other = files;
  other["Whole/content/Plain.json"] = R"({"asset": "look", "colour": "#FF0000", "needs": "food"})";
  Check(hash(other) != before, "an asset its type says matters is");
  other = files;
  other["Whole/scripts/lib/util.lua"] += "\n-- changed";
  Check(hash(other) != before, "a script's module is");
  other = files;
  other["Whole/content/Later.json"] = R"({"asset": "gizmo"})";
  Check(hash(other) != before, "an asset of an unknown kind is");
  Check(hash({{"Look/content/Plain.json", R"({"asset": "look", "colour": "#FF0000"})"}}) == 0, "a mod of looks alone has no identity");
}

// Each way to be broken: the rest loads all the same.
void CheckBroken() {
  const Files files = {
      {"Base/mod.toml", "version = \"1.4\"\n"},
      {"Base/content/Rock.json", R"({"asset": "class", "parent": "Game/Rock"})"},
      {"Child/mod.toml", "[[dependencies]]\nmod = \"Base\"\nversion = \"1.10\"\n"},
      {"Fine/mod.toml", "dependencies = [\"base\"]\nnamespace = \"base\"\n"},
      {"Fine/content/Rock.json", R"({"asset": "class", "parent": "Base/Rock"})"},
      {"Lost/mod.toml", "dependencies = [\"NotThere\"]\n"},
      {"LostToo/mod.toml", "dependencies = [\"Lost\"]\n"},
      {"RoundA/mod.toml", "dependencies = [\"RoundB\"]\n"},
      {"RoundB/mod.toml", "dependencies = [\"RoundA\"]\n"},
      {"New/mod.toml", "min_game_version = \"9.0\"\n"},
      {"BadToml/mod.toml", "name = \n"},
      {"BadToml/content/Rock.json", R"({"asset": "class", "parent": "Game/Rock"})"},
      {"Bad/content/Broken.json", "{\"asset\": \"class\", "},
      {"Bad/content/List.json", "[1, 2]"},
      {"Bad/content/Nothing.json", R"({"title": "what am I"})"},
      {"Bad/content/Gizmo.json", R"({"asset": "gizmo", "deep": {"kept": [1, 2, 3]}})"},
      {"Bad/content/Orphan.json", R"({"asset": "class", "parent": "Game/NoSuchClass"})"},
      {"Bad/content/Extra.json", R"({"asset": "class", "parent": "Game/Rock", "sparkle": true, "defaults": {"no_such": 1, "weight": "heavy"}, "components": [{"name": "What", "type": "Game/NoSuchComponent"}, {"name": "Glow", "type": "Game/Light", "properties": {"warmth": 3}}]})"},
      {"Bad/content/NoRow.json", R"({"asset": "table", "row": "Game/NoSuchStruct", "rows": []})"},
      {"Bad/content/Sand.json", R"({"asset": "packet", "weather": "Hail", "shine": 4, "spots": [{"x": 1, "y": 2}]})"},
      {"Bad/content/Refused.json", R"({"asset": "packet", "title": "bad"})"},
      {"Bad/content/Wrong.json", R"({"asset": "packet", "title": 5})"},
      {"Bad/content/Stranger.json", R"({"asset": "class", "parent": "Base/Rock"})"},
      {"Bad/content/Good.json", R"({"asset": "packet", "title": "Good"})"},
      {"Bad/content/has space/Lost.json", R"({"asset": "packet"})"},
      {"Bad/scripts/a_syntax.lua", "this is not lua"},
      {"Bad/scripts/b_hook.lua", "rex.hook(0x82000000, function() end)"},
      {"Bad/scripts/c_memory.lua", "rex.mem.u32(0x82000000)"},
      {"Bad/scripts/d_escape.lua", "require('../../Base/scripts/x')"},
      {"Bad/scripts/e_fine.lua", "rex.info('E RAN')"},
      {"Bad/plugin.dll", "MZ"},
      {"Off/content/Rock.json", R"({"asset": "class", "parent": "Game/Rock"})"},
      {"mods.json", R"({"load_order": ["Fine", "Base", "Gone"], "disabled": ["off"]})"},
  };
  const std::filesystem::path root = MakeMods("broken", files);
  Listener said;
  Check(Load(root, "1.0"), "the mods that can load do");
  Check(Loaded("Base") && Loaded("Fine") && Loaded("Bad") && Loaded("BadToml"), "each mod that can load did");
  Check(LoadedMods()[0].folder == "Base" && LoadedMods()[1].folder == "Fine", "a mod loads after what it depends on");
  Check(!Loaded("Off") && !content::FindAsset("Off/Rock"), "a mod turned off doesn't load");
  Check(FindLoadedMod("Fine") && FindLoadedMod("Fine")->name_space == "fine" && Said("Fine", "namespace"), "a namespace another has isn't given twice");
  Check(!Loaded("Child") && Said("Child", "1.10"), "a dependency that's too old refuses the mod");
  Check(!Loaded("Lost") && Said("Lost", "NotThere") && !Loaded("LostToo"), "a missing dependency refuses the mod and those on it");
  Check(!Loaded("RoundA") && Said("RoundB", "circle"), "dependencies in a circle are refused");
  Check(!Loaded("New") && Said("New", "9.0"), "a mod for a later game is refused");
  Check(Said("BadToml", "mod.toml") && content::IsA("BadToml/Rock", "Game/Rock"), "a broken mod.toml is said and the assets load");

  using enum content::AssetState;
  Check(StateOf("Bad/Broken") == kRefused && StateOf("Bad/List") == kRefused, "a file that isn't JSON is refused");
  Check(StateOf("Bad/Nothing") == kUnknown && StateOf("Bad/Gizmo") == kUnknown, "an asset of an unknown kind is kept as unknown");
  const std::optional<content::Asset> gizmo = content::FindAsset("bad/gizmo");
  Check(gizmo && gizmo->json && (*gizmo->json)["deep"]["kept"].size() == 3, "with all its file says");
  Check(StateOf("Bad/Orphan") == kRefused && Said("Bad", "Game/NoSuchClass"), "a class of an unknown class is refused and said");
  Check(StateOf("Bad/Extra") == kRead && content::ComponentsOf("Bad/Extra").size() == 1 && Said("Bad", "sparkle") && Said("Bad", "warmth"), "unknown fields, properties and components are said and the class loads");
  Check(StateOf("Bad/NoRow") == kRefused, "a table of an unknown struct is refused");
  Check(StateOf("Bad/Stranger") == kRefused && Said("Bad", "Base"), "an asset of a mod it doesn't depend on is refused");
  const nlohmann::json sand = JsonOf("Bad/Sand");
  Check(sand.value("weather", "") == "Sunny" && Said("Bad", "Hail"), "an unknown enum name is the enum's first and said");
  Check(sand["spots"].size() == 1 && !sand["spots"][0].contains("y") && Said("Bad", "shine"), "unknown fields of an asset are left out and said");
  Check(StateOf("Bad/Refused") == kRefused && StateOf("Bad/Wrong") == kRefused && content::FindGameAsset("Bad/Good"), "an asset its check refuses keeps no other from loading");
  Check(Said("Bad", "a_syntax.lua") && Said("Bad", "rex.hook isn't in the native game") && Said("Bad", "rex.mem.u32 isn't in the native game") && Said("Bad", "isn't a name of a mod's file"), "each script that fails says why");
  Check(said.Find("E RAN") == "E RAN", "the script after them runs");
  Check(Said("Bad", "native plugin"), "a native plugin is said");
  Check(RefusedMods().size() == 6, std::format("each refused mod is listed ({} of 6)", RefusedMods().size()));
}

void CheckNothing() {
  Check(!Load(MakeMods("empty", {})), "an empty folder loads nothing");
  Check(!Load(WorkFolder() / "not_there"), "a missing folder loads nothing");
  Check(!Running() && LoadedModSet().hash == 0 && content::Assets().empty() && Errors() == 0, "and nothing runs");
  Tick(1.0);
  Check(!std::filesystem::exists(WorkFolder() / "empty" / "mods.json"), "and nothing is written");
}

// The real old mods ------------------------------------------------------------------------------------------

// The folders of the old project that hold mods made for the old build.
constexpr const char* kOldModFolders[] = {"mods", "ExamplesMods", "out/build/win-amd64-relwithdebinfo/mods"};

// A file longer than this that isn't a picture is copied empty: it's a model, which nothing here reads.
constexpr uintmax_t kLongestCopied = 1024 * 1024;

bool IsPicture(const std::filesystem::path& file) {
  const std::string extension = Lower(Utf8(file.extension()));
  return extension == ".png" || extension == ".jpg" || extension == ".jpeg" || extension == ".tga" || extension == ".bmp";
}

// Copies the mods of `from` into `to`, all of them turned on. False when there are none.
bool CopyMods(const std::filesystem::path& from, const std::filesystem::path& to) {
  std::error_code error;
  bool any = false;
  for (const auto& mod : std::filesystem::directory_iterator(from, error)) {
    if (!mod.is_directory()) continue;
    any = true;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(mod.path())) {
      const std::filesystem::path target = to / entry.path().lexically_relative(from);
      if (entry.is_directory()) {
        std::filesystem::create_directories(target);
        continue;
      }
      std::filesystem::create_directories(target.parent_path());
      if (entry.file_size() > kLongestCopied && !IsPicture(entry.path())) std::ofstream(target, std::ios::binary);
      else std::filesystem::copy_file(entry.path(), target);
    }
  }
  return any;
}

// Everything the last load said, each line with how bad it is.
void PrintProblems() {
  constexpr const char* kNames[] = {"debug", "info", "warning", "error"};
  for (const Problem& problem : Problems()) std::printf("  %s: %s\n", kNames[static_cast<size_t>(problem.severity)], Describe(problem).c_str());
}

// The assets of the real test mods that are wrong on purpose, and were refused by the old build too.
constexpr std::string_view kMeantWrong[] = {"AvatarProbe/Glow_Bad", "ComponentTest/BadPhysics", "ContentNoDep/Sneaky"};
// The mod that needs one that isn't there, to see it refused.
constexpr std::string_view kMeantMissing = "ContentMissingDep";

// Whether an error is one an old mod may give: a script using what this build doesn't have (hooks, the old game's own
// functions), which costs the mod nothing but that script, or a mistake its author made to be refused.
bool Expected(const Problem& problem) {
  if (problem.text.find(".lua:") != std::string::npos) return true;
  return problem.mod == kMeantMissing || std::ranges::contains(kMeantWrong, problem.asset);
}

// What the game declares to its mods that needs nothing of the game: the packets, the old names and the variants.
void DeclareGameNames() {
  detip::native::modding::packets::Declare();
  detip::native::modding::names::Declare();
  detip::native::modding::worlds::DeclareLevelKinds();
  detip::native::modding::variants::VariantAssetsDeclare();
}

// Every old mod loads, and every asset of theirs is read as a kind that's known.
int CheckOldMods(const std::filesystem::path& repository) {
  DeclareGameNames();
  bool any = false;
  for (const char* folder : kOldModFolders) {
    const std::filesystem::path copy = WorkFolder() / "old" / Lower(NameOf(Utf8(std::filesystem::path(folder).parent_path())));
    std::filesystem::remove_all(copy);
    if (!CopyMods(repository / folder, copy)) continue;
    any = true;
    Load(copy);
    for (int frame = 0; frame < 120; ++frame) Tick(1.0 / 60.0);
    std::printf("%s: %zu mods loaded, %zu not, %zu assets, %zu errors\n", folder, LoadedMods().size(), RefusedMods().size(), content::Assets().size(), Errors());
    PrintProblems();
    for (const Problem& problem : Problems()) Check(problem.severity != Severity::kError || Expected(problem), std::format("{}: {}", folder, Describe(problem)));
    for (const content::Asset& asset : content::Assets()) Check(asset.state != content::AssetState::kUnknown, std::format("{}: {} is of a kind that's known", folder, asset.path));
    for (const RefusedMod& mod : RefusedMods()) Check(mod.folder == kMeantMissing, std::format("{}: the mod {} loads", folder, mod.folder));
  }
  if (!any) return kSkipped;
  if (failures == 0) std::printf("fabric_check: every old mod loaded\n");
  return failures == 0 ? 0 : 1;
}

int LoadFolder(const std::filesystem::path& folder) {
  DeclareGameNames();
  if (!Load(folder)) return 1;
  std::printf("%zu mods loaded, %zu not, %zu assets, %zu errors\n", LoadedMods().size(), RefusedMods().size(), content::Assets().size(), Errors());
  PrintProblems();
  return Errors() == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  const std::string_view mode = argc > 1 ? argv[1] : "";
  if (mode == "--old-mods" && argc > 2) return CheckOldMods(argv[2]);
  if (mode == "--load" && argc > 2) return LoadFolder(argv[2]);
  DeclareTestGame();
  CheckWholeMod();
  CheckPatchValues();
  CheckVariantNotes();
  CheckAvatars();
  CheckComponentTrees();
  CheckSavedAvatars();
  CheckIdentity();
  CheckBroken();
  CheckNothing();
  Stop();
  if (failures == 0) std::printf("fabric_check: every check passed\n");
  return failures == 0 ? 0 : 1;
}

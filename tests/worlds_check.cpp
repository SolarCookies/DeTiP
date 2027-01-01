// worlds_check: the mods' edits of a level's markers (game/modding/worlds, docs/native_fabric_worlds.md).
//
//   worlds_check                          edits of a small level made here: each kind, each way to be wrong, and their order
//   worlds_check --old-world <old project> <content>
//                                         the markers of the old build's Frosty world, which it copied out of Pinarctic with
//                                         their bytes, against the installed markers of Pinarctic in the install's content
//                                         folder (exit 77, skipped, when either isn't there)
//
// Its own files go into worlds_check_work beside where it runs.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "fabric/content/map_edits.h"
#include "fabric/fabric.h"
#include "fabric/report.h"
#include "game/modding/worlds/level_edits.h"
#include "game/modding/worlds/level_kinds.h"
#include "game/modding/worlds/world_file.h"
#include "game/modding/worlds/world_script.h"

using namespace detip::native;
using modding::worlds::Change;
using modding::worlds::EditResult;
using modding::worlds::Names;

namespace {

constexpr int kSkipped = 77;
constexpr const char* kWorld = "TiP/Garden";
constexpr int32_t kSignBack = 2167;
constexpr int32_t kSignToMod = 3000;

int failures = 0;

void Check(bool passed, std::string_view what) {
  if (passed) return;
  ++failures;
  std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
}

const std::filesystem::path& WorkFolder() {
  static const std::filesystem::path folder = std::filesystem::current_path() / "worlds_check_work";
  return folder;
}

void DeclareGame() {
  fabric::content::DeclareWorld({.path = kWorld});
  fabric::content::DeclareWorld({.path = "TiP/Arctic"});
  modding::worlds::DeclareLevelKinds();
  modding::worlds::DeclareWorldFile();
  fabric::content::DeclareMapEditKind({.path = "TiP/Unmade"});
}

// Loads one mod whose one map edit has `edits`, a JSON array.
std::vector<fabric::content::WorldEdit> EditsOf(const std::string& edits) {
  const std::filesystem::path root = WorkFolder() / "mods";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "Level" / "content");
  std::ofstream(root / "Level" / "mod.toml") << "name = \"Level\"\n";
  std::ofstream(root / "Level" / "content" / "Edit.json") << std::format(R"({{"asset": "map_edit", "world": "{}", "edits": {}}})", kWorld, edits);
  fabric::Stop();
  fabric::ClearProblems();
  Check(fabric::Start({.mods_dir = root, .game_version = {}}), "the mod loads");
  return fabric::content::WorldEdits(kWorld);
}

// A game of a few names: an aid is its asset's first letters, a tag and a cue a number of its own.
Names TestNames() {
  return {
      .asset = [](std::string_view name, uint8_t* aid) {
        const bool there = name == "aid_model_tree" || name == "aid_model_rock" || name == "aid_fxemitter_mist";
        std::memset(aid, 0, marker::kAidSize);
        if (there) std::memcpy(aid, name.data() + name.size() - 4, 4);
        return there;
      },
      .ownModel = [](std::string_view path, std::string* why) -> std::string {
        if (path == "Level/Rock") return "aid_model_rock";
        if (path != "Level/Lost") *why = "no such file";
        return path == "Level/Lost" ? "aid_model_lost" : "";
      },
      .tag = [](std::string_view name) { return name == "sunflower" ? 700 : name == "sign" ? 2168 : 0; },
      .cue = [](std::string_view name) { return name == "birds" ? 0xB1Du : 0u; },
      .isClass = [](std::string_view name) { return name == "avatar" || name == "signpost"; },
      .makesOne = [](const marker::marker_s& marker, std::string_view name) { return name == "avatar" || marker.common.markerId == 27; },
      .isWaySign = [](int32_t tag) { return tag == kSignToMod; },
      .describe = [](const marker::marker_s& marker) { return std::format("marker {}", marker.common.uniqueId); },
      .signTo = [](std::string_view world, std::string* why) {
        if (world != "Level/Isle") *why = "no such world";
        return world == "Level/Isle" ? kSignToMod : 0;
      },
  };
}

marker::marker_s Own(uint16_t type, uint16_t id, float x) {
  marker::marker_s marker;
  std::memset(&marker, 0, sizeof(marker));
  marker.common.markerId = type;
  marker.common.uniqueId = id;
  marker.common.pos = {x, 0.0f, 0.0f};
  marker.common.scale = 1.0f;
  return marker;
}

// The level's own: a tree, a rock near it, an object, the way to a trap area and a point pinatas come in at.
std::vector<marker::marker_s> OwnMarkers() {
  std::vector<marker::marker_s> markers = {Own(3, 1, 0.0f), Own(3, 2, 4.0f), Own(27, 3, 100.0f), Own(27, 4, 200.0f), Own(21, 5, 300.0f)};
  std::memcpy(markers[0].avatar.modelAid, "tree", 4);
  std::memcpy(markers[0].avatar.animAid, "sway", 4);
  std::memcpy(markers[1].avatar.animAid, "roll", 4);
  markers[2].pinataPlaceTag.tag = 700;
  markers[3].pinataPlaceTag.tag = 2168;
  return markers;
}

struct Made {
  std::vector<marker::marker_s> markers;
  std::vector<EditResult> results;
};

Made MakeAll(const std::string& edits) {
  Made made{.markers = OwnMarkers(), .results = {}};
  uint32_t next = 0;
  for (const fabric::content::WorldEdit& edit : EditsOf(edits)) made.results.push_back(MakeEdit(edit, {.level = 3, .edit = next++}, TestNames(), made.markers));
  return made;
}

bool Is(const Made& made, size_t edit, Change change, size_t problems) { return edit < made.results.size() && made.results[edit].change == change && made.results[edit].problems.size() == problems; }

void CheckAdding() {
  const Made made = MakeAll(R"([
    {"name": "Rock", "kind": "TiP/ShowModel", "transform": {"position": [1, 2, 3], "rotation": [0, 90, 0], "scale": [2, 2, 2]}, "values": {"model": "rock"}},
    {"name": "Flower", "kind": "TiP/GameObject", "transform": {"position": [5, 0, 5]}, "values": {"tag": "sunflower"}},
    {"name": "Mist", "kind": "TiP/Marker/Emitter", "values": {"effect": "aid_fxemitter_mist", "id": 77}},
    {"name": "Taken", "kind": "TiP/Marker/SoundSource", "values": {"cue": "birds", "id": 1}},
    {"name": "Stretched", "kind": "TiP/ShowModel", "transform": {"scale": [1, 2, 1]}, "values": {"model": "aid_model_tree", "shadow": false}}
  ])");
  Check(made.results.size() == 5 && made.markers.size() == 10, "five markers are added");
  if (made.markers.size() != 10) return;
  const marker::marker_s& rock = made.markers[5];
  Check(Is(made, 0, Change::kAdded, 0) && rock.common.markerId == 3 && rock.common.uniqueId == modding::worlds::kFirstModMarker && rock.common.addedByMod == 1, "a model is an avatar marker with an id of the mods'");
  Check(rock.common.pos.y == 2.0f && rock.common.scale == 2.0f && std::abs(rock.common.pyr.y - 1.5707963f) < 1e-6f, "its place, scale and turn, in radians");
  Check(std::memcmp(rock.avatar.modelAid, "rock", 4) == 0 && rock.avatar.modelOverride == 2, "its model, and the shadow the levels' props have");
  Check(Is(made, 1, Change::kAdded, 0) && made.markers[6].common.markerId == 27 && made.markers[6].pinataPlaceTag.tag == 700 && made.markers[6].pinataPlaceTag.addedInLevel == 3 && made.markers[6].common.uniqueId == modding::worlds::kFirstModMarker + 1, "a game object is a tag's marker with the next id");
  Check(Is(made, 2, Change::kAdded, 0) && made.markers[7].common.uniqueId == 77 && made.markers[7].emitter.unknown_50 == 1, "a marker keeps an id that's free, and an emitter has the word they all have");
  Check(Is(made, 3, Change::kAdded, 1) && made.markers[8].soundSource.cue.hash == 0xB1D && made.markers[8].common.uniqueId != 1, "an id another kind has is not taken twice, and its author is told");
  Check(Is(made, 4, Change::kAdded, 1) && made.markers[9].avatar.modelOverride == 0, "three scales become one, and its author is told");
}

// The markers of the mods' avatars: which edit has the rest of each, and three scales that are the avatar's own.
void CheckSpawning() {
  const Made made = MakeAll(R"([
    {"name": "Rock", "kind": "TiP/ShowModel", "values": {"model": "rock"}},
    {"name": "Statue", "kind": "Spawn", "class": "Level/Statue", "transform": {"position": [1, 2, 3], "scale": [1, 2, 1]}, "values": {"colour": "Red"}},
    {"name": "Later", "kind": "TiP/Unmade"}
  ])");
  Check(made.results.size() == 3 && made.markers.size() == 7, "a model and an avatar are added");
  if (made.markers.size() != 7) return;
  const marker::marker_s& statue = made.markers[6];
  Check(Is(made, 1, Change::kAdded, 0) && statue.common.markerId == marker::kMarkerTypeModAvatar && statue.common.addedByMod == 2 && statue.common.pos.z == 3.0f, "an avatar is a marker of the port's own type where the edit says");
  Check(statue.modAvatar.level == 3 && statue.modAvatar.edit == 1, "which names its edit");
  Check(Is(made, 2, Change::kNone, 1), "a kind nothing makes yet is told");
}

void CheckChanging() {
  const Made made = MakeAll(R"([
    {"name": "Moved", "kind": "TiP/Marker/Avatar", "transform": {"position": [0, 9, 0]}, "values": {"id": 2}},
    {"name": "Shaded", "kind": "TiP/Marker/Avatar", "values": {"id": 1, "shadow_type": 2}},
    {"name": "Rocky", "kind": "TiP/ReplaceModel", "transform": {"position": [4, 9, 0]}, "values": {"model": "rock", "class": "avatar"}},
    {"name": "Air", "kind": "TiP/Marker/PinataSpawn", "values": {"id": 5, "kind": 1}}
  ])");
  Check(made.markers.size() == 5, "nothing is added");
  Check(Is(made, 0, Change::kChanged, 0) && made.markers[1].common.pos.y == 9.0f && made.markers[1].common.addedByMod == 0, "one of the level's own is moved");
  Check(Is(made, 1, Change::kChanged, 0) && made.markers[0].avatar.modelOverride == 2 && std::memcmp(made.markers[0].avatar.animAid, "sway", 4) == 0, "only what the edit gives is changed");
  Check(Is(made, 2, Change::kChanged, 0) && std::memcmp(made.markers[1].avatar.modelAid, "rock", 4) == 0 && made.markers[1].avatar.animAid[0] == 0, "the nearest prop has the new model, without the old one's animation");
  Check(Is(made, 3, Change::kChanged, 0) && made.markers[4].pinataSpawn.kind == 1 && made.markers[4].common.pos.x == 300.0f, "a transform that says nothing leaves its place");
}

// A material is the marker's object's, known by the edit that gives it.
void CheckDressing() {
  const Made made = MakeAll(R"([
    {"name": "Plain", "kind": "TiP/ShowModel", "values": {"model": "rock"}},
    {"name": "Red", "kind": "TiP/ShowModel", "values": {"model": "rock", "material": "Level/Red"}},
    {"name": "Painted", "kind": "TiP/ReplaceModel", "transform": {"position": [4, 9, 0]}, "values": {"material": "Level/Red", "class": "avatar"}}
  ])");
  Check(made.markers.size() == 7, "two models are added");
  if (made.markers.size() != 7) return;
  Check(Is(made, 0, Change::kAdded, 0) && made.markers[5].avatar.dressedByEdit == 0, "a model without a material wears none");
  Check(Is(made, 1, Change::kAdded, 0) && made.markers[6].avatar.dressedInLevel == 3 && made.markers[6].avatar.dressedByEdit == 2, "a model with one names its edit");
  const bool dressed = made.markers[0].avatar.dressedByEdit == 3 || made.markers[1].avatar.dressedByEdit == 3;
  Check(Is(made, 2, Change::kChanged, 0) && dressed, "one of the level's own wears one and keeps its model");
}

// An object may name a material or none. One that named none ended the program as a garden with a mod's signpost loaded.
void CheckMaterials() {
  using modding::worlds::MaterialOf;
  const std::vector<fabric::content::WorldEdit> edits = EditsOf(R"([
    {"name": "Bare sign", "kind": "TiP/WorldSignpost", "values": {"world": "Level/Isle"}},
    {"name": "Red sign", "kind": "TiP/WorldSignpost", "values": {"world": "Level/Isle", "material": "Level/Red"}},
    {"name": "Bare flower", "kind": "TiP/GameObject", "values": {"tag": "sunflower"}},
    {"name": "Bird", "kind": "TiP/Marker/SoundSource", "values": {"cue": "birds"}}
  ])");
  Check(edits.size() == 4, "the four objects are read");
  if (edits.size() != 4) return;
  Check(MaterialOf(edits[0]).empty() && MaterialOf(edits[2]).empty(), "an object that names no material has none");
  Check(MaterialOf(edits[1]) == "Level/Red", "a signpost's material is the one it names");
  Check(MaterialOf(edits[3]).empty(), "a kind that has no material has none");
}

void CheckHiding() {
  const Made made = MakeAll(R"([
    {"name": "Tree", "kind": "TiP/HideObject", "transform": {"position": [-1, 0, 0]}},
    {"name": "Far", "kind": "TiP/HideObject", "transform": {"position": [50, 0, 0]}, "values": {"radius": 5}},
    {"name": "Way", "kind": "TiP/HideObject", "transform": {"position": [200, 0, 0]}},
    {"name": "Sign", "kind": "TiP/HideObject", "transform": {"position": [4, 0, 0]}, "values": {"radius": 500, "class": "signpost"}},
    {"name": "NoClass", "kind": "TiP/HideObject", "values": {"class": "dragon"}},
    {"name": "Added", "kind": "TiP/ShowModel", "transform": {"position": [500, 0, 0]}, "values": {"model": "rock"}},
    {"name": "AddedGone", "kind": "TiP/HideObject", "transform": {"position": [500, 0, 0]}}
  ])");
  Check(Is(made, 0, Change::kRemoved, 0) && !made.results[0].done.empty(), "the nearest object is left out, and the log says which");
  Check(Is(made, 1, Change::kNone, 1), "nothing within the radius is an author's mistake");
  Check(Is(made, 2, Change::kNone, 1), "the way to a trap area stays");
  Check(Is(made, 3, Change::kRemoved, 0), "the class picks which");
  Check(Is(made, 4, Change::kNone, 1), "a class the game hasn't is told");
  Check(Is(made, 6, Change::kRemoved, 0), "an edit can take away what one before it added");
  Check(made.markers.size() == 3 && made.markers[0].common.uniqueId == 2 && made.markers[1].common.uniqueId == 4 && made.markers[2].common.uniqueId == 5, "the rest stay in their order");
}

void CheckWrong() {
  const Made made = MakeAll(R"([
    {"name": "NoModel", "kind": "TiP/ShowModel", "values": {"model": "castle"}},
    {"name": "NoTag", "kind": "TiP/GameObject", "values": {"tag": "dragon"}},
    {"name": "Nameless", "kind": "TiP/GameObject"},
    {"name": "BadData", "kind": "TiP/Marker/Avatar", "values": {"data": "12zz"}},
    {"name": "OtherData", "kind": "TiP/Marker/Avatar", "values": {"data": "00080001000000000000000000000000000000000000000000000000000000003f8000000000000000000000"}},
    {"name": "BigId", "kind": "TiP/Marker/Avatar", "values": {"id": 70000}},
    {"name": "BigByte", "kind": "TiP/Marker/Region", "values": {"region": 300}},
    {"name": "Unread", "kind": "TiP/Marker/ClimbPole"}
  ])");
  for (size_t edit = 0; edit < 7; ++edit) Check(Is(made, edit, Change::kNone, 1), std::format("wrong edit {} makes nothing and is told", edit));
  Check(Is(made, 7, Change::kAdded, 1), "a kind nothing reads is kept and told");
  Check(made.markers.size() == 6, "the level has its own and that one");
}

// The models of a mod's own, named by the path of their asset.
void CheckOwnModels() {
  const Made made = MakeAll(R"([
    {"name": "Rock", "kind": "TiP/ShowModel", "values": {"model": "Level/Rock"}},
    {"name": "Marked", "kind": "TiP/Marker/Avatar", "values": {"model": "Level/Rock"}},
    {"name": "Missing", "kind": "TiP/ShowModel", "values": {"model": "Level/Castle"}},
    {"name": "Unmade", "kind": "TiP/ShowModel", "values": {"model": "Level/Lost"}}
  ])");
  Check(made.markers.size() == 7, "two models of a mod's own are added");
  if (made.markers.size() != 7) return;
  Check(Is(made, 0, Change::kAdded, 0) && std::memcmp(made.markers[5].avatar.modelAid, "rock", 4) == 0, "a model is found by the path of its asset");
  Check(Is(made, 1, Change::kAdded, 0) && std::memcmp(made.markers[6].avatar.modelAid, "rock", 4) == 0, "and by a marker's own field");
  Check(Is(made, 2, Change::kNone, 1) && made.results[2].problems[0].contains("Level/content/Castle.json: no such file"), "one that isn't there names its file, and says why");
  Check(Is(made, 3, Change::kNone, 1) && made.results[3].problems[0].contains("Level/content/Lost.json"), "one the game doesn't find is told");
}

void CheckProblems() {
  const std::vector<fabric::content::WorldEdit> edits = EditsOf(R"([{"name": "Rock", "kind": "TiP/ShowModel", "values": {"model": "rock", "shadow": "dark"}}])");
  Check(edits.size() == 1 && !edits[0].Gives("shadow") && edits[0].Gives("model"), "a value that doesn't fit isn't given");
  Check(!fabric::content::MapEditProblem("Level/Edit", "Rock").empty(), "it's kept for who shows the edit");
  fabric::content::SetWorld(kWorld);
  fabric::Tick(1.0 / 60.0);
  Check(!fabric::content::MapEditProblem("Level/Edit", "Rock").empty(), "the world being entered doesn't forget it");
  Check(fabric::content::WorldEdits("TiP/Arctic").empty(), "another world has none of them");
}

// The signs between areas: one to a mod's world, and none that a mod can take from the level.
void CheckSigns() {
  const Made made = MakeAll(R"([
    {"name": "Way", "kind": "TiP/WorldSignpost", "transform": {"position": [50, 0, 0]}, "values": {"world": "Level/Isle"}},
    {"name": "Nowhere", "kind": "TiP/WorldSignpost", "values": {"world": "Level/Atlantis"}},
    {"name": "Hidden", "kind": "TiP/HideObject", "transform": {"position": [50, 0, 0]}},
    {"name": "Moved", "kind": "TiP/Marker/PinataPlaceTag", "transform": {"position": [210, 0, 0]}, "values": {"id": 4}},
    {"name": "Another", "kind": "TiP/Marker/PinataPlaceTag", "values": {"id": 4, "tag": "sunflower"}}
  ])");
  Check(Is(made, 0, Change::kAdded, 0) && made.markers.back().pinataPlaceTag.tag == kSignToMod, "a signpost to a mod's world is its tag's marker");
  Check(Is(made, 1, Change::kNone, 1), "a signpost to no world is told");
  Check(Is(made, 2, Change::kNone, 1), "a mod's signpost can't be hidden");
  Check(Is(made, 3, Change::kChanged, 0) && made.markers[3].common.pos.x == 210.0f, "a signpost of the game's can be moved");
  Check(Is(made, 4, Change::kNone, 1) && made.markers[3].pinataPlaceTag.tag == 2168, "a signpost of the game's can't become something else");
}

// A mod's world as it starts: without what it has its own of, only the scenery of the garden, and always with a way back.
void CheckOwnWorld() {
  using modding::worlds::KeepWayBack;
  using modding::worlds::StartWorld;
  std::vector<marker::marker_s> own = OwnMarkers();
  own.push_back(Own(27, 6, 400.0f));
  own.back().pinataPlaceTag.tag = kSignBack;
  std::vector<marker::marker_s> markers = own;
  StartWorld(std::vector<std::string>{"TiP/Marker/PinataPlaceTag"}, false, markers);
  Check(markers.size() == 3, "the kinds it owns are left out");
  KeepWayBack(own, markers);
  Check(markers.size() == 4 && markers.back().pinataPlaceTag.tag == kSignBack && markers.back().common.pos.x == 400.0f, "the way back is where the level has it");
  KeepWayBack(own, markers);
  Check(markers.size() == 4, "one way back is enough");
  markers = OwnMarkers();
  StartWorld({}, true, markers);
  Check(markers.size() == 3, "the garden's objects stay in the garden");
  KeepWayBack({}, markers);
  Check(markers.size() == 4 && markers.back().pinataPlaceTag.tag == kSignBack, "a level that never had a way back gets one");
}

// The fields of a world's file and the level script made of them.
void CheckWorldScript() {
  using modding::worlds::GameLevelOf;
  std::vector<std::string> problems;
  const modding::worlds::WorldFile file = modding::worlds::ReadWorldFile(R"({"title": "Isle", "light": {"sun": "#102030", "fog": "#0A0B0C", "fog_opacity": 0.25}})", problems);
  Check(problems.empty() && file.title == "Isle" && file.light.sun == modding::worlds::Colour{0x10, 0x20, 0x30} && !file.light.ambient, "a world's fields are read");
  modding::worlds::ReadWorldFile(R"({"title": 3, "light": {"sun": "yellow stuff"}})", problems);
  Check(problems.size() == 2, "a wrong title and a wrong colour are told");
  problems.clear();
  Check(modding::worlds::ReadWorldFile(R"({"nobody_yet": "Find its variants first."})", problems).nobodyYet == "Find its variants first." && problems.empty(), "what a player is told while nobody comes is read");

  problems.clear();
  Check(!file.visitors && !modding::worlds::ReadWorldFile(R"({"visitors": null})", problems).visitors, "a world without a list leaves it to the species");
  const auto nobody = modding::worlds::ReadWorldFile(R"({"visitors": []})", problems).visitors;
  Check(nobody && nobody->empty() && problems.empty(), "an empty list is for nobody");
  const auto visitors = modding::worlds::ReadWorldFile(R"({"visitors": [{"species": "all", "variant": "Level/Gold", "needs": ["master_romancer", "variant_3"], "bait": "Nugget", "weight": 4}, {"species": ["worm", "bear"], "needs": "luck"}, {"variant": "Level/Gold"}, {"species": ["worm"]}]})", problems).visitors;
  Check(visitors && visitors->size() == 2 && problems.size() == 2, "an entry that needs what nobody can have, or names no species, is told and lets nobody in");
  if (visitors && visitors->size() == 2) {
    const modding::worlds::WorldVisitor& gold = visitors->front();
    Check(gold.species.empty() && gold.variant == "Level/Gold" && gold.needs.size() == 2 && gold.bait == std::vector<std::string>{"Nugget"} && gold.weight == 4, "an entry for every species is read whole");
    Check((*visitors)[1].species.size() == 1 && (*visitors)[1].weight == 10, "one with only a species has the usual weight");
  }

  const modding::worlds::GameLevel& desert = *GameLevelOf("TiP/Desert");
  const auto read = [&desert](std::string_view name) {
    using nlohmann::json;
    if (name == desert.weather) return json::parse(R"({"ops": [{"op": "Set_Fog_Parameters", "fogColour": [255, 255, 255], "fogOpacity": 0.1}]})");
    if (name != desert.script) return json();
    json ops = json::parse(R"([{"op": "Setup_SetBackground", "backgroundModelAid": "aid_model_own"}, {"op": "Setup_PinataRunPinataScript"}, {"op": "Set_Light2_Parameters", "directionalLightColour": [1, 1, 1], "ambientLightColour": [2, 2, 2]}])");
    ops.push_back({{"op", "Setup_DependsOn"}, {"dependencyAid", desert.markers}});
    ops.push_back({{"op", "Execute_ScriptAsset"}, {"scriptAid", desert.weather}});
    return json{{"asset", desert.script}, {"ops", ops}};
  };
  std::string why;
  const nlohmann::json script = MakeLevelScript(desert, desert, {.script = "aid_script_isle", .markers = "aid_marker_isle", .backdrop = "aid_model_isle"}, file.light, read, &why);
  Check(script.is_object() && script["asset"] == "aid_script_isle" && script["ops"].size() == 5, "the level's script is made without the story, with the fog after the weather");
  if (!script.is_object() || script["ops"].size() != 5) return;
  const nlohmann::json& ops = script["ops"];
  Check(ops[0]["backgroundModelAid"] == "aid_model_isle", "it has the world's backdrop");
  Check(ops[1]["directionalLightColour"] == nlohmann::json({0x10, 0x20, 0x30}) && ops[1]["ambientLightColour"] == nlohmann::json({2, 2, 2}), "it has the world's light, and the level's own where the file says none");
  Check(ops[2]["dependencyAid"] == "aid_marker_isle" && ops[4]["fogOpacity"] == 0.25, "it has the world's markers and fog");
  Check(MakeLevelScript(*GameLevelOf("TiP/Arctic"), desert, {}, {}, read, &why).is_null() && !why.empty(), "a level that can't be read is told");
}

// The old world ------------------------------------------------------------------------------------------------

// Each installed asset's aid by its name.
std::map<std::string, uint64_t> ReadIndex(const std::filesystem::path& file) {
  std::map<std::string, uint64_t> aids;
  std::ifstream in(file);
  for (std::string line; std::getline(in, line);) {
    std::stringstream cells(line);
    std::string name, aid;
    if (std::getline(cells, name, ',') && std::getline(cells, aid, ',') && aid.size() == 16) aids[name] = std::strtoull(aid.c_str(), nullptr, 16);
  }
  return aids;
}

uint64_t AidOf(const uint8_t* bytes) {
  uint64_t aid = 0;
  for (size_t i = 0; i < marker::kAidSize; ++i) aid = aid << 8 | bytes[i];
  return aid;
}

bool Near(float a, float b) { return std::abs(a - b) <= 1e-3f + 1e-5f * std::abs(b); }

// Whether two turns, in radians, are the same way round.
bool SameTurn(float a, float b) { return std::abs(std::remainder(a - b, 6.2831853f)) < 1e-3f; }

int CheckOldWorld(const std::filesystem::path& old_project, const std::filesystem::path& content) {
  const std::filesystem::path mod = old_project / "out/build/win-amd64-relwithdebinfo/mods/WorldTravelTest";
  const std::filesystem::path installed = content / "marker/aid_marker_pinata_game_garden_arctic_base.json";
  if (!std::filesystem::exists(mod) || !std::filesystem::exists(installed)) return kSkipped;
  const std::filesystem::path root = WorkFolder() / "old";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root);
  std::filesystem::copy(mod, root / "WorldTravelTest", std::filesystem::copy_options::recursive);
  Check(fabric::Start({.mods_dir = root, .game_version = {}}), "the old mod loads");

  const std::map<std::string, uint64_t> aids = ReadIndex(content / "index.csv");
  Names names = TestNames();
  names.asset = [&aids](std::string_view name, uint8_t* aid) {
    const auto found = aids.find(std::string(name));
    for (size_t i = 0; i < marker::kAidSize; ++i) aid[i] = found != aids.end() ? static_cast<uint8_t>(found->second >> (56 - 8 * i)) : 0;
    return found != aids.end();
  };
  names.tag = [](std::string_view) { return 700; };
  std::vector<marker::marker_s> made;
  for (const fabric::content::WorldEdit& edit : fabric::content::WorldEdits("WorldTravelTest/Frosty")) {
    const EditResult result = MakeEdit(edit, {}, names, made);
    Check(result.change == Change::kAdded, std::format("{} is added", edit.name));
    for (const std::string& problem : result.problems) std::printf("%s (%s): %s\n", edit.name.c_str(), edit.kind.c_str(), problem.c_str());
  }

  std::map<int, nlohmann::json> own;
  std::ifstream in(installed);
  const nlohmann::json level = nlohmann::json::parse(in);
  for (const nlohmann::json& marker : level["markers"]) own[marker["uniqueId"].get<int>()] = marker;
  size_t compared = 0;
  for (const marker::marker_s& marker : made) {
    const auto found = own.find(marker.common.uniqueId);
    if (found == own.end() || found->second["type"] != marker::kMarkerTypeNames[marker.common.markerId]) continue;
    ++compared;
    const nlohmann::json& was = found->second;
    const std::string what = std::format("{} {}", was["type"].get<std::string>(), marker.common.uniqueId);
    Check(Near(marker.common.pos.x, was["pos"][0]) && Near(marker.common.pos.y, was["pos"][1]) && Near(marker.common.pos.z, was["pos"][2]), what + " is where it was");
    Check(SameTurn(marker.common.pyr.p, was["pyr"][0]) && SameTurn(marker.common.pyr.y, was["pyr"][1]) && SameTurn(marker.common.pyr.r, was["pyr"][2]), what + " is turned as it was");
    Check(Near(marker.common.scale, was["scale"]) && marker.common.createLocalInNetGame == was["createLocalInNetGame"], what + " has its scale and its flag");
    if (marker.common.markerId == 3) Check(AidOf(marker.avatar.modelAid) == aids.at(was["modelAid"]) && marker.avatar.modelOverride == was["modelOverride"], what + " has its model and shadow");
    if (marker.common.markerId == 8) Check(AidOf(marker.emitter.aid) == aids.at(was["aid"]) && marker.emitter.unknown_50 == was["unknown50"] && Near(marker.emitter.unknown_64[2], was["unknown64"][2]), what + " has its effect and its further values");
    if (marker.common.markerId == 21) Check(marker.pinataSpawn.spawnPoint == was["spawnPoint"] && marker.pinataSpawn.kind == was["kind"] && marker.pinataSpawn.entryType == was["entryType"] && Near(marker.pinataSpawn.unknown_30, was["unknown30"]), what + " is the spawn point it was");
  }
  std::printf("worlds_check: %zu markers of the old world, %zu of them compared with the level's own %zu\n", made.size(), compared, own.size());
  Check(compared > 40, "most of the level's own markers were there to compare");
  return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  DeclareGame();
  if (argc > 3 && std::string_view(argv[1]) == "--old-world") {
    const int result = CheckOldWorld(argv[2], argv[3]);
    fabric::Stop();
    return result;
  }
  CheckAdding();
  CheckSpawning();
  CheckChanging();
  CheckDressing();
  CheckMaterials();
  CheckHiding();
  CheckWrong();
  CheckOwnModels();
  CheckProblems();
  CheckSigns();
  CheckOwnWorld();
  CheckWorldScript();
  fabric::Stop();
  if (failures == 0) std::printf("worlds_check: every check passed\n");
  return failures == 0 ? 0 : 1;
}

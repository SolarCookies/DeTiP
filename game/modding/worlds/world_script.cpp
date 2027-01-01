#include "game/modding/worlds/world_script.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "fabric/names.h"
#include "game/app/app_scene_types.h"

namespace detip::native::modding::worlds {

namespace {

using json = nlohmann::json;

constexpr std::string_view kArctic = "TiP/Arctic";
constexpr std::string_view kDesert = "TiP/Desert";

constexpr GameLevel kLevels[] = {
    {"TiP/Garden", "aid_script_pinata_game_garden_base", "aid_marker_pinata_game_garden_base", "aid_script_pinata_game_subscripts_weather", app::kAppSceneIdDessertDesert},
    {kArctic, "aid_script_pinata_game_garden_arctic_base", "aid_marker_pinata_game_garden_arctic_base", "aid_script_pinata_game_subscripts_subgarden_arcticweather", app::kAppSceneIdPinarctic},
    {kDesert, "aid_script_pinata_game_garden_desert_base", "aid_marker_pinata_game_garden_desert_base", "aid_script_pinata_game_subscripts_subgarden_desertweather", app::kAppSceneIdDessertDesert},
};

// The operations of a level's script, and the names of their operands.
constexpr const char* kOps = "ops";
constexpr const char* kOp = "op";
constexpr std::string_view kDependsOn = "Setup_DependsOn";
constexpr const char* kDependency = "dependencyAid";
constexpr std::string_view kRunScript = "Execute_ScriptAsset";
constexpr const char* kScript = "scriptAid";
constexpr std::string_view kSetBackground = "Setup_SetBackground";
constexpr const char* kBackgroundModel = "backgroundModelAid";
constexpr std::string_view kSetLight = "Set_Light2_Parameters";
constexpr std::string_view kSetFog = "Set_Fog_Parameters";
constexpr const char* kFogColour = "fogColour";
constexpr const char* kFogOpacity = "fogOpacity";

// What the level a world is made from gives to a trap area's script: its scenery, its size, and how it is seen.
constexpr std::string_view kOfLevel[] = {kSetBackground, "Setup_PinataSetGardenSize", "Set_PostParameters", kSetLight};

// The Dessert Desert's challenges, which are the player's garden's story.
constexpr std::string_view kStory = "Setup_PinataRunPinataScript";
constexpr std::string_view kController = "Setup_CreateSceneController";
constexpr const char* kControllerParams = "paramsAid";
constexpr std::string_view kStoryController = "aid_objparams_pinata_scenecontrol_script";

bool Is(const json& op, std::string_view name) {
  return op.is_object() && op.value(kOp, std::string()) == name;
}

json* FindOp(json& ops, std::string_view name) {
  const auto found = std::ranges::find_if(ops, [name](const json& op) { return Is(op, name); });
  return found != ops.end() ? &*found : nullptr;
}

bool IsStory(const json& op) {
  return Is(op, kStory) || (Is(op, kController) && op.value(kControllerParams, std::string()) == kStoryController);
}

json ReadOps(std::string_view script, const std::function<json(std::string_view)>& read, std::string* why) {
  const json file = read(script);
  if (!file.is_object() || !file.contains(kOps) || !file[kOps].is_array()) {
    *why = std::format("{} can't be read", script);
    return json();
  }
  return file[kOps];
}

template <typename T>
void Give(json& op, const char* operand, const std::optional<T>& value) {
  if (value) {
    op[operand] = *value;
  }
}

}  // namespace

const GameLevel* GameLevelOf(std::string_view world) {
  const auto found = std::ranges::find_if(kLevels, [world](const GameLevel& level) { return fabric::Same(level.world, world); });
  return found != std::end(kLevels) ? &*found : nullptr;
}

json MakeLevelScript(const GameLevel& from, const GameLevel& weather, const LevelNames& names, const WorldLight& light, const std::function<json(std::string_view)>& read, std::string* why) {
  // A trap area's own script has the controllers a trap area needs, the garden's has those there is one of in the game.
  const GameLevel& area = *GameLevelOf(from.like == app::kAppSceneIdPinarctic ? kArctic : kDesert);
  json ops = ReadOps(area.script, read, why);
  json levelOps = ReadOps(from.script, read, why);
  json weatherOps = ReadOps(weather.weather, read, why);
  if (ops.is_null() || levelOps.is_null() || weatherOps.is_null()) {
    return json();
  }
  ops.erase(std::remove_if(ops.begin(), ops.end(), IsStory), ops.end());
  for (const std::string_view name : kOfLevel) {
    json* const to = FindOp(ops, name);
    const json* const own = FindOp(levelOps, name);
    if (to != nullptr && own != nullptr) {
      *to = *own;
    }
  }
  for (json& op : ops) {
    if (Is(op, kDependsOn) && op.value(kDependency, std::string()) == area.markers) {
      op[kDependency] = names.markers;
    } else if (Is(op, kRunScript) && op.value(kScript, std::string()) == area.weather) {
      op[kScript] = weather.weather;
    } else if (Is(op, kSetBackground) && !names.backdrop.empty()) {
      op[kBackgroundModel] = names.backdrop;
    }
  }
  if (json* const sun = FindOp(ops, kSetLight)) {
    Give(*sun, "directionalLightColour", light.sun);
    Give(*sun, "ambientLightColour", light.ambient);
    Give(*sun, "modelAmbientLightColour", light.models);
  }
  // The weather's script sets the fog, so the world's comes after it.
  if (json* const fog = FindOp(weatherOps, kSetFog); fog != nullptr && (light.fog || light.fogOpacity)) {
    Give(*fog, kFogColour, light.fog);
    Give(*fog, kFogOpacity, light.fogOpacity);
    ops.push_back(*fog);
  }
  return {{"asset", names.script}, {kOps, std::move(ops)}};
}

}  // namespace detip::native::modding::worlds

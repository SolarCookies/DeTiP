// The script loader: a script asset (a level's set up, a sub script it runs, a house interior's, a competition's or a
// mini game's), installed as content/script/<name>.json by the installer's script converter (install/
// converters/script.cpp, docs/native_install.md 2.4 and 10.4), given to the game as its native record: the script's
// ops, one script::scriptOp_s each (game/script/script_types.h), in one block, the End op last. sceneSetupEnterScene
// and the Execute_ScriptAsset op open it through assetManOpen, and scriptListTick steps through the ops one record at
// a time, offering each to the op handlers.
//
// The json gives the ops in order, each its name and its operands by the record's member names:
//
//   {"asset": "aid_script_pinata_game_subscripts_visualsetup", "aid": "...",
//    "ops": [{"op": "Set_DepthOfField", "nearBoundDistance": 9.143, ...}, {"op": "Set_CubeFog_Parameters", "enabled": 1}]}
//
// An op is one of kScriptOpNames other than "End" (the script ends after its last op, where the loader adds the End
// op), or "Op_<two hex digits>" for an op of the console's op size table with no operands. Every operand its op has is
// read by name at its own width and kind: words whole numbers in their range, floats numbers (or the bits of a value
// that is not a finite number as "0x7fc00000"), an asset id the name of an asset of the install (16 hex digits for one
// none has, empty for none), a colour three bytes [r, g, b], a direction three floats, a tag or flag name text of at
// most 63 characters. A json lacking operands is refused naming every one it lacks (with its op's place); a value its
// operand cannot hold, or an op that is none, is refused naming it. Keys the op does not have are not read.

#include <charconv>
#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "core/native_alloc.h"
#include "game/script/script_types.h"

namespace detip::native::assets {

namespace {

namespace sc = script;

// Reads an op's operands from its json object by name, noting every name the object lacks and the first value that
// does not fit.
class OpFill {
 public:
  OpFill(const Index& index, std::vector<std::string>& missing, std::string& error) : index_(index), missing_(missing), error_(error) {}

  // The op the next reads are for: its json object and its place ("ops[3] (Setup_SetFlags)").
  void Begin(const nlohmann::json& object, std::string where) {
    object_ = &object;
    where_ = std::move(where);
  }

  void Read(std::string_view name, int32_t& out) { Whole(Need(name), name, &out, INT32_MIN, INT32_MAX); }
  void Read(std::string_view name, uint32_t& out) { Whole(Need(name), name, &out, 0, UINT32_MAX); }

  void Read(std::string_view name, float& out) { Float(Need(name), name, &out); }

  // An asset id: the eight bytes native modules keep, zero for an empty name.
  void Read(std::string_view name, uint8_t (&out)[sc::kScriptAidBytes]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    uint64_t aid = 0;
    const bool text = value->is_string();
    const bool empty = text && value->get_ref<const std::string&>().empty();
    if (!text || (!empty && !records::ParseAid(value->get_ref<const std::string&>(), index_, &aid))) {
      Bad(name, "not an asset of the install or 16 hex digits");
    }
    records::StoreAid(out, aid);
  }

  // A tag or flag name: text of at most N - 1 characters, the rest of the array zero.
  template <size_t N>
  void Read(std::string_view name, char (&out)[N]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_string() || value->get_ref<const std::string&>().size() >= N) {
      Bad(name, std::format("not text of at most {} characters", N - 1));
      return;
    }
    const std::string& text = value->get_ref<const std::string&>();
    std::memset(out, 0, N);
    std::memcpy(out, text.data(), text.size());
  }

  // A colour: three bytes [r, g, b].
  void Read(std::string_view name, sc::scriptRgb_s& out) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_array() || value->size() != 3) {
      Bad(name, "not three bytes [r, g, b]");
      return;
    }
    uint8_t* const channels[] = {&out.r, &out.g, &out.b};
    for (size_t i = 0; i < 3; ++i) {
      Whole(&(*value)[i], name, channels[i], 0, UINT8_MAX);
    }
  }

  // A direction: three floats [pitch, yaw, roll].
  void Read(std::string_view name, ml::mlRot_s& out) {
    float values[3] = {};
    Floats(name, values, 3);
    out = {values[0], values[1], values[2]};
  }

  // A run of N floats.
  template <size_t N>
  void Read(std::string_view name, float (&out)[N]) {
    Floats(name, out, N);
  }

  void Bad(std::string_view name, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("{} \"{}\": {}", where_, name, why);
    }
  }

 private:
  const nlohmann::json* Need(std::string_view name) {
    const auto found = object_->find(std::string(name));
    if (found == object_->end()) {
      missing_.push_back(std::format("{} \"{}\"", where_, name));
      return nullptr;
    }
    return &*found;
  }

  template <typename T>
  void Whole(const nlohmann::json* value, std::string_view name, T* out, int64_t low, int64_t high) {
    if (value == nullptr) {
      return;
    }
    if (!value->is_number_integer()) {
      Bad(name, "not a whole number");
      return;
    }
    const int64_t number = value->get<int64_t>();
    if (number < low || number > high) {
      Bad(name, std::format("{} is out of its range", number));
      return;
    }
    *out = static_cast<T>(number);
  }

  void Float(const nlohmann::json* value, std::string_view name, float* out) {
    if (value == nullptr) {
      return;
    }
    if (value->is_number()) {
      *out = value->get<float>();
    } else if (!value->is_string() || !records::ParseFloat(value->get_ref<const std::string&>(), out)) {
      Bad(name, "not a number");
    }
  }

  void Floats(std::string_view name, float* out, size_t count) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_array() || value->size() != count) {
      Bad(name, std::format("not {} numbers", count));
      return;
    }
    for (size_t i = 0; i < count; ++i) {
      Float(&(*value)[i], name, &out[i]);
    }
  }

  const Index& index_;
  std::vector<std::string>& missing_;
  std::string& error_;
  const nlohmann::json* object_ = nullptr;
  std::string where_;
};

// ---------------------------------------------------------------------------------------------------------------------
// The operands of each op, by member name (the members of game/script/script_types.h)
// ---------------------------------------------------------------------------------------------------------------------

void FillOperands(OpFill& f, sc::scriptOp_s& op) {
  switch (op.opcode) {
    case sc::kScriptOpSetBackground:
      f.Read("backgroundModelAid", op.setBackground.backgroundModelAid);
      f.Read("aStarDataAid", op.setBackground.aStarDataAid);
      f.Read("requireAStar", op.setBackground.requireAStar);
      break;
    case sc::kScriptOpCreateSceneController:
      f.Read("paramsAid", op.createSceneController.paramsAid);
      break;
    case sc::kScriptOpPreloadStats:
      f.Read("statsAid", op.preloadStats.statsAid);
      break;
    case sc::kScriptOpSetFlags:
      f.Read("flags", op.setFlags.flags);
      break;
    case sc::kScriptOpActorsFreeze:
      f.Read("actors", op.actorsFreeze.actors);
      break;
    case sc::kScriptOpStartTune:
      f.Read("audioCue", op.startTune.audioCue);
      f.Read("volume", op.startTune.volume);
      f.Read("muteAmbient", op.startTune.muteAmbient);
      break;
    case sc::kScriptOpStartAmbientTune:
      f.Read("audioCue", op.startAmbientTune.audioCue);
      f.Read("volume", op.startAmbientTune.volume);
      break;
    case sc::kScriptOpSetLight:
      f.Read("ambientLightColour", op.setLight.ambientLightColour);
      f.Read("directionalLightColour", op.setLight.directionalLightColour);
      f.Read("directionalLightPYR", op.setLight.directionalLightPYR);
      break;
    case sc::kScriptOpSetLight2:
      f.Read("ambientLightColour", op.setLight2.ambientLightColour);
      f.Read("modelAmbientLightColour", op.setLight2.modelAmbientLightColour);
      f.Read("directionalLightColour", op.setLight2.directionalLightColour);
      f.Read("directionalLightPYR", op.setLight2.directionalLightPYR);
      break;
    case sc::kScriptOpSwapObject:
      f.Read("markerId", op.swapObject.markerId);
      f.Read("paramsAid", op.swapObject.paramsAid);
      f.Read("yawAdd", op.swapObject.yawAdd);
      break;
    case sc::kScriptOpSetSkyDome:
      f.Read("skyDomeModelAid", op.setSkyDome.skyDomeModelAid);
      break;
    case sc::kScriptOpAvatarActivate:
      f.Read("tag", op.avatarActivate.tag);
      break;
    case sc::kScriptOpRemoveObject:
      f.Read("uniqueId", op.removeObject.uniqueId);
      break;
    case sc::kScriptOpMoveCameraToPoint:
      f.Read("id", op.moveCameraToPoint.id);
      break;
    case sc::kScriptOpDisableTriggerWalkToDestRegion:
      f.Read("regionId", op.disableTriggerWalkToDestRegion.regionId);
      break;
    case sc::kScriptOpAvatarExplode:
      f.Read("uniqueId", op.avatarExplode.uniqueId);
      break;
    case sc::kScriptOpShadowLightDirection:
      f.Read("angleDeg", op.shadowLightDirection.angleDeg);
      break;
    case sc::kScriptOpActorsRemoveFromScene:
      f.Read("character", op.actorsRemoveFromScene.character);
      break;
    case sc::kScriptOpBackgroundSetSwitch:
      f.Read("switchId", op.backgroundSetSwitch.switchId);
      f.Read("switchValue", op.backgroundSetSwitch.switchValue);
      break;
    case sc::kScriptOpSetGameFlag:
      f.Read("flag", op.setGameFlag.flag);
      f.Read("set", op.setGameFlag.set);
      f.Read("reset", op.setGameFlag.reset);
      break;
    case sc::kScriptOpActorsSetSwitch:
      f.Read("character", op.actorsSetSwitch.character);
      f.Read("switchId", op.actorsSetSwitch.switchId);
      f.Read("switchValue", op.actorsSetSwitch.switchValue);
      break;
    case sc::kScriptOpCreateSceneControllerWithParams:
      f.Read("controllerAid", op.createSceneControllerWithParams.controllerAid);
      f.Read("paramsAid", op.createSceneControllerWithParams.paramsAid);
      break;
    case sc::kScriptOpSetBackgroundParams:
      f.Read("backgroundParamsAid", op.setBackgroundParams.backgroundParamsAid);
      break;
    case sc::kScriptOpSetMarkerAsset:
      f.Read("markerAid", op.setMarkerAsset.markerAid);
      break;
    case sc::kScriptOpAddWeatherComponent:
      f.Read("weatherComponentAid", op.addWeatherComponent.weatherComponentAid);
      break;
    case sc::kScriptOpExecuteScriptAsset:
      f.Read("scriptAid", op.executeScriptAsset.scriptAid);
      break;
    case sc::kScriptOpSetFog:
      f.Read("fogColour", op.setFog.fogColour);
      f.Read("fogOpacity", op.setFog.fogOpacity);
      break;
    case sc::kScriptOpSetFogNearFar:
      f.Read("fogNearDist", op.setFogNearFar.fogNearDist);
      f.Read("fogFarDist", op.setFogNearFar.fogFarDist);
      break;
    case sc::kScriptOpSetDepthOfField:
      f.Read("nearBoundDistance", op.setDepthOfField.nearBoundDistance);
      f.Read("farBoundDistance", op.setDepthOfField.farBoundDistance);
      f.Read("nearFocusDistance", op.setDepthOfField.nearFocusDistance);
      f.Read("farFocusDistance", op.setDepthOfField.farFocusDistance);
      break;
    case sc::kScriptOpSetCubeFog:
      f.Read("enabled", op.setCubeFog.enabled);
      break;
    case sc::kScriptOpSetAppSceneId:
      f.Read("id", op.setAppSceneId.id);
      break;
    case sc::kScriptOpSetDesaturation:
      f.Read("desaturateScalar", op.setDesaturation.desaturateScalar);
      f.Read("gainScalar", op.setDesaturation.gainScalar);
      f.Read("rgb", op.setDesaturation.rgb);
      break;
    case sc::kScriptOpDependsOn:
      f.Read("dependencyAid", op.dependsOn.dependencyAid);
      break;
    case sc::kScriptOpSetPostParams: {
      sc::scriptOpSetPostParams_s& x = op.setPostParams;
      f.Read("autoExposure", x.autoExposure);
      f.Read("key", x.key);
      f.Read("exposureBase", x.exposureBase);
      f.Read("exposureScale", x.exposureScale);
      f.Read("adaptationRate", x.adaptationRate);
      f.Read("luminancePower", x.luminancePower);
      f.Read("bloom", x.bloom);
      f.Read("bloomLevel", x.bloomLevel);
      f.Read("blurRadius", x.blurRadius);
      f.Read("bloomStrength", x.bloomStrength);
      f.Read("curve", x.curve);
      f.Read("unknown48", x.unknown48);
      f.Read("curveWeights", x.curveWeights);
      break;
    }
    case sc::kScriptOpPinataSetGardenSize:
      f.Read("maxWidthOfGarden", op.pinataSetGardenSize.maxWidthOfGarden);
      f.Read("gardenWidth", op.pinataSetGardenSize.gardenWidth);
      f.Read("widthOfPerimeter", op.pinataSetGardenSize.widthOfPerimeter);
      f.Read("depth", op.pinataSetGardenSize.depth);
      break;
    case sc::kScriptOpPinataSetHaveDiggableSurface:
      f.Read("haveDiggableSurface", op.pinataSetHaveDiggableSurface.haveDiggableSurface);
      break;
    case sc::kScriptOpPinataSetDefaultGardenDesc:
      f.Read("descAid", op.pinataSetDefaultGardenDesc.descAid);
      break;
    case sc::kScriptOpPinataSetTimeSpline:
      f.Read("timeSplineAid", op.pinataSetTimeSpline.timeSplineAid);
      break;
    case sc::kScriptOpPinataUIMasterScene:
      f.Read("scriptAid", op.pinataUIMasterScene.scriptAid);
      break;
    case sc::kScriptOpPinataUnlockStuff:
      f.Read("unlockBasicsOnly", op.pinataUnlockStuff.unlockBasicsOnly);
      break;
    case sc::kScriptOpPinataSetGardenWidthFromProfile:
      f.Read("fallbackWidth", op.pinataSetGardenWidthFromProfile.fallbackWidth);
      f.Read("secondWidth", op.pinataSetGardenWidthFromProfile.secondWidth);
      break;
    case sc::kScriptOpPinataSetHaveTables:
      f.Read("haveTables", op.pinataSetHaveTables.haveTables);
      break;
    case sc::kScriptOpPinataRunPinataScript:
      f.Read("scriptAid", op.pinataRunPinataScript.scriptAid);
      break;
    case sc::kScriptOpPinataSetTimeOfDay:
      f.Read("hours", op.pinataSetTimeOfDay.hours);
      f.Read("minutes", op.pinataSetTimeOfDay.minutes);
      f.Read("seconds", op.pinataSetTimeOfDay.seconds);
      break;
    default:  // the ops with no operands
      break;
  }
}

// The op of a name: one of kScriptOpNames other than End, or "Op_<two hex digits>" for any op of the table; none
// (kScriptOpCount) otherwise.
uint32_t OpOf(std::string_view name) {
  for (const sc::scriptOpName_s& entry : sc::kScriptOpNames) {
    if (entry.name == name) {
      return entry.opcode == sc::kScriptOpEnd ? sc::kScriptOpCount : entry.opcode;
    }
  }
  constexpr std::string_view kPrefix = "Op_";
  if (name.size() != kPrefix.size() + 2 || !name.starts_with(kPrefix)) {
    return sc::kScriptOpCount;
  }
  uint32_t op = 0;
  const auto result = std::from_chars(name.data() + kPrefix.size(), name.data() + name.size(), op, 16);
  if (result.ec != std::errc() || result.ptr != name.data() + name.size() || op == sc::kScriptOpEnd || op >= sc::kScriptOpCount) {
    return sc::kScriptOpCount;
  }
  // An op that has a name is given by its name.
  for (const sc::scriptOpName_s& entry : sc::kScriptOpNames) {
    if (entry.opcode == op) {
      return sc::kScriptOpCount;
    }
  }
  return op;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("ops") || !json["ops"].is_array()) {
    *problem = request.file.string() + " is not a script's json (ops)";
    return false;
  }
  const nlohmann::json& ops = json["ops"];
  // The ops and the End after them, in one block of plain records.
  const size_t count = ops.size() + 1;
  const size_t bytes = count * sizeof(sc::scriptOp_s);
  auto* script = static_cast<sc::scriptOp_s*>(AllocateCleared(bytes, alignof(sc::scriptOp_s)));
  if (script == nullptr) {
    *problem = "out of memory";
    return false;
  }
  std::vector<std::string> missing;
  std::string error;
  OpFill fill(request.index, missing, error);
  for (size_t i = 0; i < ops.size(); ++i) {
    const nlohmann::json& object = ops[i];
    const nlohmann::json* name = object.is_object() && object.contains("op") ? &object["op"] : nullptr;
    const uint32_t opcode = name != nullptr && name->is_string() ? OpOf(name->get_ref<const std::string&>()) : sc::kScriptOpCount;
    if (opcode == sc::kScriptOpCount) {
      if (error.empty()) {
        error = std::format("ops[{}] is no op (its \"op\" must be an op's name other than End, or Op_<two hex digits> for an op with no name)", i);
      }
      continue;
    }
    script[i].opcode = opcode;
    fill.Begin(object, std::format("ops[{}] ({})", i, name->get_ref<const std::string&>()));
    FillOperands(fill, script[i]);
  }
  script[ops.size()].opcode = sc::kScriptOpEnd;
  if (!missing.empty()) {
    std::string names;
    for (const std::string& item : missing) {
      names += std::format("{}{}", names.empty() ? "" : ", ", item);
    }
    *problem = std::format("{} lacks the operand{} {}", request.file.string(), missing.size() == 1 ? "" : "s", names);
  } else if (!error.empty()) {
    *problem = std::format("{}: {}", request.file.string(), error);
  }
  if (!problem->empty()) {
    Free(script);
    return false;
  }
  out.kind = kKindRecords;
  out.data = script;
  out.dataSize = static_cast<uint32_t>(bytes);
  out.release = nullptr;  // one block from the native allocator
  return true;
}

}  // namespace

extern const Loader kLoaderScript;
const Loader kLoaderScript{
    .type = "script",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets

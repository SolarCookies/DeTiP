// script_check: the installed script assets, as the script loader gives them to the game (the native record, an array
// of script::scriptOp_s ended by the End op, game/script/script_types.h), against what stage 1 reads from the game's
// own pack (docs/native_install.md 10, Adding an asset type; the converter is install/converters/script.cpp,
// the loader assets/loaders/script.cpp).
//
// Stage 1 reads a script in place: its .data, a run of big endian ops its runner (scriptListTick, 0x8227B6A0) steps
// through by each op's length in the op size table (0x82BF75C0) up to op 0, each handler reading its op's operands at
// fixed offsets. So for every script asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, steps through it as the
// runner does, loads content/script/<name>.json through the loader, and compares op by op and operand by operand:
//
// * the same number of ops, the record's last one the End op, the pack's script ending exactly at its end;
// * each op's number;
// * each operand the native handlers read against the pack's value at the offset stage 1's handlers read it (written
//   here from stage 1's sceneScript2SetupExecute, MusicExecute, MiscExecute, AvatarExecute, ActorsExecute,
//   BackgroundExecute and scenePinataScript2Execute, not from the converter's layouts): words and floats by their bits,
//   colours by their three bytes, aids by their eight bytes, names as text;
// * every byte of an op no operand is read from zero in the pack, so the record leaves out nothing the asset holds.
//
// Usage: script_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no script assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "game/script/script_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderScript;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace sc = detip::native::script;

constexpr int kSkipped = 77;

// The bytes of each op (the op size table at 0x82BF75C0), by which stage 1's runner steps.
constexpr uint32_t kOpSizes[sc::kScriptOpCount] = {
    8,  32, 16, 16, 16, 8,  8,  8,  72, 72, 80, 16, 8,  16, 152, 8,  8,  8,  8,  24, 152, 24, 144, 80, 8,  8,  8,  8,  72, 80, 8,  8,
    16, 72, 8,  8,  8,  344, 8, 8,  8,  24, 40, 16, 8,  8,  8,  8,  8,  16, 8,  8,  72,  8,  72,  8,  8,  8,  16, 8,  8,  16, 16, 8,
    72, 16, 80, 16, 72, 8,  8,  8,  8,  8,  8,  24, 8,  24, 16, 16, 352, 72, 16, 16, 24, 72, 8,  16, 136, 72, 80, 80, 72, 72, 80, 16,
    8,  24, 8,  8,  48, 16, 72, 16, 72, 16, 80, 72, 72, 72, 8,  8,  80, 8,  16, 48, 8,  72, 8,  8,  72, 8,  72, 8,  8,  16, 72, 72,
    80, 8,  72, 16, 8,  8,  8,  8,  368, 8, 8,  80, 8,  8,  32, 8,  72, 8,  8,  8,  72, 72, 8,  72, 16, 72, 8,  16, 16, 72, 80, 80,
    8,  8,  8,  8,  8,  8,  8,  64, 24, 16, 16, 16, 264, 8, 16, 16, 16, 24, 32, 8,  8,  16, 16, 88, 24, 8,  16, 16, 16, 8,  24, 8,
    8,  8,  16, 16,
};

// The name of an op, for the report.
std::string OpName(uint32_t op) {
  for (const sc::scriptOpName_s& entry : sc::kScriptOpNames) {
    if (entry.opcode == op) {
      return std::string(entry.name);
    }
  }
  char text[8];
  std::snprintf(text, sizeof(text), "Op_%02X", op);
  return text;
}

// One op of the pack held against its record: each operand compared with the pack's bytes at stage 1's offset, the
// bytes compared remembered so the rest can be checked to be zero.
class OpCheck {
 public:
  OpCheck(tests::Failures& failures, const std::string& asset, size_t index, const uint8_t* op, uint32_t size) : failures_(failures), asset_(asset), index_(index), op_(op), covered_(size, false) {
    Cover(0, 4);  // the op word
  }

  void Word(const char* name, uint32_t offset, uint32_t value) {
    Cover(offset, 4);
    const uint32_t pack = detip::install::LoadBigU32(op_ + offset);
    ++values_;
    if (pack != value) {
      failures_.Fail("%s: op %zu %s (+%u) is %u, the pack's %u", asset_.c_str(), index_, name, offset, value, pack);
    }
  }
  void Word(const char* name, uint32_t offset, int32_t value) { Word(name, offset, static_cast<uint32_t>(value)); }
  void Float(const char* name, uint32_t offset, float value) { Word(name, offset, std::bit_cast<uint32_t>(value)); }
  void Rot(const char* name, uint32_t offset, const native::ml::mlRot_s& value) {
    Float(name, offset, value.p);
    Float(name, offset + 4, value.y);
    Float(name, offset + 8, value.r);
  }

  void Rgb(const char* name, uint32_t offset, const sc::scriptRgb_s& value) {
    Cover(offset, 3);
    ++values_;
    if (op_[offset] != value.r || op_[offset + 1] != value.g || op_[offset + 2] != value.b) {
      failures_.Fail("%s: op %zu %s (+%u) is %u %u %u, the pack's %u %u %u", asset_.c_str(), index_, name, offset, value.r, value.g, value.b, op_[offset], op_[offset + 1], op_[offset + 2]);
    }
  }

  void Aid(const char* name, uint32_t offset, const uint8_t* value) {
    Cover(offset, 8);
    ++values_;
    if (std::memcmp(op_ + offset, value, 8) != 0) {
      failures_.Fail("%s: op %zu %s (+%u) is %016llx, the pack's %016llx", asset_.c_str(), index_, name, offset, static_cast<unsigned long long>(tests::AidOf(value)), static_cast<unsigned long long>(tests::AidOf(op_ + offset)));
    }
  }

  void Text(const char* name, uint32_t offset, const char* value, uint32_t room) {
    Cover(offset, room);
    ++values_;
    if (std::memcmp(op_ + offset, value, room) != 0) {
      failures_.Fail("%s: op %zu %s (+%u) is \"%.*s\", the pack's \"%.*s\"", asset_.c_str(), index_, name, offset, static_cast<int>(room), value, static_cast<int>(room), reinterpret_cast<const char*>(op_ + offset));
    }
  }

  // Every byte no operand was read from must be zero in the pack.
  void Rest() {
    for (size_t i = 0; i < covered_.size(); ++i) {
      if (!covered_[i] && op_[i] != 0) {
        failures_.Fail("%s: op %zu has byte +%zu (%02x) the record does not hold", asset_.c_str(), index_, i, op_[i]);
      }
    }
  }

  uint32_t Values() const { return values_; }

 private:
  void Cover(uint32_t offset, uint32_t bytes) {
    for (uint32_t i = 0; i < bytes && offset + i < covered_.size(); ++i) {
      covered_[offset + i] = true;
    }
  }

  tests::Failures& failures_;
  const std::string& asset_;
  size_t index_;
  const uint8_t* op_;
  std::vector<bool> covered_;
  uint32_t values_ = 0;
};

// The operands of an op, at the offsets stage 1's handlers read them (stage 1 game/scene/scene_script2 and
// scene_pinata_script2.cpp).
void CheckOperands(OpCheck& c, const sc::scriptOp_s& op) {
  switch (op.opcode) {
    case sc::kScriptOpSetBackground:  // the model +8 copied, the A* word +0x18
      c.Aid("backgroundModelAid", 8, op.setBackground.backgroundModelAid);
      c.Aid("aStarDataAid", 16, op.setBackground.aStarDataAid);
      c.Word("requireAStar", 24, op.setBackground.requireAStar);
      break;
    case sc::kScriptOpCreateSceneController:  // LoadSceneController(scene, op + 8)
      c.Aid("paramsAid", 8, op.createSceneController.paramsAid);
      break;
    case sc::kScriptOpPreloadStats:  // the bundle aid copied from op + 8
      c.Aid("statsAid", 8, op.preloadStats.statsAid);
      break;
    case sc::kScriptOpSetFlags:  // Load(op, 8)
      c.Word("flags", 8, op.setFlags.flags);
      break;
    case sc::kScriptOpActorsFreeze:
      c.Word("actors", 4, op.actorsFreeze.actors);
      break;
    case sc::kScriptOpStartTune:
      c.Word("audioCue", 4, op.startTune.audioCue);
      c.Float("volume", 8, op.startTune.volume);
      c.Word("muteAmbient", 12, op.startTune.muteAmbient);
      break;
    case sc::kScriptOpStartAmbientTune:
      c.Word("audioCue", 4, op.startAmbientTune.audioCue);
      c.Float("volume", 8, op.startAmbientTune.volume);
      break;
    case sc::kScriptOpSetLight:  // SetSceneLight(op, 4, 4, 8, 12)
      c.Rgb("ambientLightColour", 4, op.setLight.ambientLightColour);
      c.Rgb("directionalLightColour", 8, op.setLight.directionalLightColour);
      c.Rot("directionalLightPYR", 12, op.setLight.directionalLightPYR);
      break;
    case sc::kScriptOpSetLight2:  // SetSceneLight(op, 4, 8, 12, 16)
      c.Rgb("ambientLightColour", 4, op.setLight2.ambientLightColour);
      c.Rgb("modelAmbientLightColour", 8, op.setLight2.modelAmbientLightColour);
      c.Rgb("directionalLightColour", 12, op.setLight2.directionalLightColour);
      c.Rot("directionalLightPYR", 16, op.setLight2.directionalLightPYR);
      break;
    case sc::kScriptOpSwapObject:
      c.Word("markerId", 4, op.swapObject.markerId);
      c.Aid("paramsAid", 8, op.swapObject.paramsAid);
      c.Float("yawAdd", 16, op.swapObject.yawAdd);
      break;
    case sc::kScriptOpSetSkyDome:  // glModelMake(op + 8)
      c.Aid("skyDomeModelAid", 8, op.setSkyDome.skyDomeModelAid);
      break;
    case sc::kScriptOpAvatarActivate:
      c.Text("tag", 4, op.avatarActivate.tag, sc::kScriptNameSize);
      break;
    case sc::kScriptOpRemoveObject:
      c.Word("uniqueId", 4, op.removeObject.uniqueId);
      break;
    case sc::kScriptOpMoveCameraToPoint:
      c.Word("id", 4, op.moveCameraToPoint.id);
      break;
    case sc::kScriptOpDisableTriggerWalkToDestRegion:
      c.Word("regionId", 4, op.disableTriggerWalkToDestRegion.regionId);
      break;
    case sc::kScriptOpAvatarExplode:
      c.Word("uniqueId", 4, op.avatarExplode.uniqueId);
      break;
    case sc::kScriptOpShadowLightDirection:  // Float(op, 4)
      c.Float("angleDeg", 4, op.shadowLightDirection.angleDeg);
      break;
    case sc::kScriptOpActorsRemoveFromScene:
      c.Text("character", 4, op.actorsRemoveFromScene.character, sc::kScriptNameSize);
      break;
    case sc::kScriptOpBackgroundSetSwitch:
      c.Word("switchId", 4, op.backgroundSetSwitch.switchId);
      c.Word("switchValue", 8, op.backgroundSetSwitch.switchValue);
      break;
    case sc::kScriptOpSetGameFlag:
      c.Text("flag", 4, op.setGameFlag.flag, sc::kScriptNameSize);
      c.Word("set", 68, op.setGameFlag.set);
      c.Word("reset", 72, op.setGameFlag.reset);
      break;
    case sc::kScriptOpActorsSetSwitch:
      c.Text("character", 4, op.actorsSetSwitch.character, sc::kScriptNameSize);
      c.Word("switchId", 68, op.actorsSetSwitch.switchId);
      c.Word("switchValue", 72, op.actorsSetSwitch.switchValue);
      break;
    case sc::kScriptOpCreateSceneControllerWithParams:  // LoadSceneController(scene, op + 16)
      c.Aid("controllerAid", 8, op.createSceneControllerWithParams.controllerAid);
      c.Aid("paramsAid", 16, op.createSceneControllerWithParams.paramsAid);
      break;
    case sc::kScriptOpSetBackgroundParams:
      c.Aid("backgroundParamsAid", 8, op.setBackgroundParams.backgroundParamsAid);
      break;
    case sc::kScriptOpSetMarkerAsset:  // assetDbExists(op + 8)
      c.Aid("markerAid", 8, op.setMarkerAsset.markerAid);
      break;
    case sc::kScriptOpAddWeatherComponent:  // assetManOpen_821D1CD0(op + 8)
      c.Aid("weatherComponentAid", 8, op.addWeatherComponent.weatherComponentAid);
      break;
    case sc::kScriptOpExecuteScriptAsset:  // assetManOpen_821D1CD0(op + 8)
      c.Aid("scriptAid", 8, op.executeScriptAsset.scriptAid);
      break;
    case sc::kScriptOpSetFog:  // Channel(op, 4, 5, 6), Float(op, 8)
      c.Rgb("fogColour", 4, op.setFog.fogColour);
      c.Float("fogOpacity", 8, op.setFog.fogOpacity);
      break;
    case sc::kScriptOpSetFogNearFar:
      c.Float("fogNearDist", 4, op.setFogNearFar.fogNearDist);
      c.Float("fogFarDist", 8, op.setFogNearFar.fogFarDist);
      break;
    case sc::kScriptOpSetDepthOfField:  // Float(op, 4, 8, 12, 16)
      c.Float("nearBoundDistance", 4, op.setDepthOfField.nearBoundDistance);
      c.Float("farBoundDistance", 8, op.setDepthOfField.farBoundDistance);
      c.Float("nearFocusDistance", 12, op.setDepthOfField.nearFocusDistance);
      c.Float("farFocusDistance", 16, op.setDepthOfField.farFocusDistance);
      break;
    case sc::kScriptOpSetCubeFog:
      c.Word("enabled", 4, op.setCubeFog.enabled);
      break;
    case sc::kScriptOpSetAppSceneId:
      c.Word("id", 4, op.setAppSceneId.id);
      break;
    case sc::kScriptOpSetDesaturation:  // Channel(op, 12, 13, 14), Float(op, 4), Float(op, 8)
      c.Float("desaturateScalar", 4, op.setDesaturation.desaturateScalar);
      c.Float("gainScalar", 8, op.setDesaturation.gainScalar);
      c.Rgb("rgb", 12, op.setDesaturation.rgb);
      break;
    case sc::kScriptOpDependsOn:
      c.Aid("dependencyAid", 8, op.dependsOn.dependencyAid);
      break;
    case sc::kScriptOpSetPostParams: {  // sceneSetPostParams(op + 4): postParams_s from +4
      const sc::scriptOpSetPostParams_s& x = op.setPostParams;
      c.Word("autoExposure", 4, x.autoExposure);
      c.Float("key", 8, x.key);
      c.Float("exposureBase", 12, x.exposureBase);
      c.Float("exposureScale", 16, x.exposureScale);
      c.Float("adaptationRate", 20, x.adaptationRate);
      c.Float("luminancePower", 24, x.luminancePower);
      c.Word("bloom", 28, x.bloom);
      c.Word("bloomLevel", 32, x.bloomLevel);
      c.Float("blurRadius", 36, x.blurRadius);
      c.Float("bloomStrength", 40, x.bloomStrength);
      c.Word("curve", 44, x.curve);
      c.Float("unknown48", 48, x.unknown48);
      for (uint32_t i = 0; i < sc::kScriptPostCurveWeights; ++i) {
        c.Float("curveWeights", 52 + 4 * i, x.curveWeights[i]);
      }
      break;
    }
    case sc::kScriptOpPinataSetGardenSize:  // +4 the largest width, +8 the width asset, +16 the perimeter, +20 the depth
      c.Word("maxWidthOfGarden", 4, op.pinataSetGardenSize.maxWidthOfGarden);
      c.Aid("gardenWidth", 8, op.pinataSetGardenSize.gardenWidth);
      c.Word("widthOfPerimeter", 16, op.pinataSetGardenSize.widthOfPerimeter);
      c.Word("depth", 20, op.pinataSetGardenSize.depth);
      break;
    case sc::kScriptOpPinataSetHaveDiggableSurface:
      c.Word("haveDiggableSurface", 4, op.pinataSetHaveDiggableSurface.haveDiggableSurface);
      break;
    case sc::kScriptOpPinataSetDefaultGardenDesc:  // read by nothing in retail
      c.Aid("descAid", 8, op.pinataSetDefaultGardenDesc.descAid);
      break;
    case sc::kScriptOpPinataSetTimeSpline:
      c.Aid("timeSplineAid", 8, op.pinataSetTimeSpline.timeSplineAid);
      break;
    case sc::kScriptOpPinataUIMasterScene:
      c.Aid("scriptAid", 8, op.pinataUIMasterScene.scriptAid);
      break;
    case sc::kScriptOpPinataUnlockStuff:
      c.Word("unlockBasicsOnly", 4, op.pinataUnlockStuff.unlockBasicsOnly);
      break;
    case sc::kScriptOpPinataSetGardenWidthFromProfile:
      c.Aid("fallbackWidth", 8, op.pinataSetGardenWidthFromProfile.fallbackWidth);
      c.Aid("secondWidth", 16, op.pinataSetGardenWidthFromProfile.secondWidth);
      break;
    case sc::kScriptOpPinataSetHaveTables:
      c.Word("haveTables", 4, op.pinataSetHaveTables.haveTables);
      break;
    case sc::kScriptOpPinataRunPinataScript:
      c.Aid("scriptAid", 8, op.pinataRunPinataScript.scriptAid);
      break;
    case sc::kScriptOpPinataSetTimeOfDay:
      c.Word("hours", 4, op.pinataSetTimeOfDay.hours);
      c.Word("minutes", 8, op.pinataSetTimeOfDay.minutes);
      c.Word("seconds", 12, op.pinataSetTimeOfDay.seconds);
      break;
    default:  // the End and the ops that read nothing
      break;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: script_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("script") == 0) {
    std::printf("script_check: skipped (no pack under %s or no script assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t ops = 0, values = 0, bytes = 0;
  std::map<uint32_t, uint64_t> counts;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "script") continue;
    ++assets;
    if (row.file.empty()) {
      failures.Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block) {
      failures.Fail("%s: not read from the pack", row.name.c_str());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderScript.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto* record = static_cast<const sc::scriptOp_s*>(loaded.data);
    const size_t count = loaded.dataSize / sizeof(sc::scriptOp_s);
    const int before = failures.Count();
    bytes += block->size();

    // The script stepped as stage 1's runner steps it, op by op beside the record's.
    size_t at = 0, o = 0;
    bool ended = false;
    while (!ended) {
      if (at + 4 > block->size()) {
        failures.Fail("%s: the pack's script has no End op", row.name.c_str());
        break;
      }
      const uint32_t number = detip::install::LoadBigU32(block->data() + at);
      if (number >= sc::kScriptOpCount || at + kOpSizes[number] > block->size()) {
        failures.Fail("%s: the pack's op %zu (+%zu) is %u, past the op table or the asset's end", row.name.c_str(), o, at, number);
        break;
      }
      if (o >= count) {
        failures.Fail("%s: the record has %zu ops, the pack more", row.name.c_str(), count);
        break;
      }
      const sc::scriptOp_s& op = record[o];
      if (op.opcode != number) {
        failures.Fail("%s: op %zu is %s, the pack's %s", row.name.c_str(), o, OpName(op.opcode).c_str(), OpName(number).c_str());
        break;
      }
      OpCheck check(failures, row.name, o, block->data() + at, kOpSizes[number]);
      CheckOperands(check, op);
      check.Rest();
      values += check.Values();
      ++counts[number];
      at += kOpSizes[number];
      ++o;
      ended = number == sc::kScriptOpEnd;
    }
    if (ended && at != block->size()) {
      failures.Fail("%s: the pack's script ends at +%zu, its asset at +%zu", row.name.c_str(), at, block->size());
    }
    if (ended && o != count) {
      failures.Fail("%s: the record has %zu ops, the pack %zu", row.name.c_str(), count, o);
    }
    ops += o;
    if (failures.Count() == before) ++same;
    native::Free(loaded.data);  // one block from the native allocator (the loader gives no release)
  }

  std::printf("script: %u assets, %u the same as the pack op by op, %llu ops (the End ones included), %llu operands compared, %llu bytes\n", assets, same, static_cast<unsigned long long>(ops), static_cast<unsigned long long>(values), static_cast<unsigned long long>(bytes));
  for (const auto& [op, n] : counts) std::printf("  %s: %llu\n", OpName(op).c_str(), static_cast<unsigned long long>(n));
  if (failures.Count() > 0) {
    std::printf("script_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("script_check: all match\n");
  return 0;
}

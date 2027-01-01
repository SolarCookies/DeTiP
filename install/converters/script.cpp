// The script converter (docs/native_install.md 2.4 and 10.4): every script asset (type script, 222 in the retail
// build: each level's set up, the sub scripts it runs, the house interiors', the competitions' and the mini games')
// to one json file, content/script/<name>.json. Each is the only asset of a plain caff, one .data section with no
// relocations: a flat run of big endian ops, each its op word and that op's operands, its length fixed by the op (the
// op size table at 0x82BF75C0, which scriptListTick steps by), up to op 0 that ends it (docs/re/level_scripts.md).
//
// The game reads each asset as its native record (game/script/script_types.h: an array of script::scriptOp_s, one an
// op, the End op last), which the script loader (assets/loaders/script.cpp) fills by name. So the json gives
// the ops in order, each its name (the beta PDB's dbScript_<Op> names, "Op_<two hex digits>" for an op with no name
// and no operands) and its operands by the beta's member names, each at its own width and kind; the End op is not
// written, the script ends after its last op:
//
//   {"asset": "aid_script_pinata_game_subscripts_visualsetup", "aid": "...",
//    "ops": [
//     {"op": "Set_DepthOfField", "nearBoundDistance": 9.143, "farBoundDistance": 776.5, ...},
//     {"op": "Set_CubeFog_Parameters", "enabled": 1}]}
//
// Words are numbers (signed or not as the member is), floats the shortest decimal that reads back to the same float,
// asset ids the asset's name (16 hex digits for an aid no asset of the index has, empty for none), colours three
// bytes [r, g, b], a direction three floats, tag and flag names text. What an op's layout names nothing for (the word
// after the op word before an 8 byte aligned aid, a colour's fourth byte, the padding at an op's end) must be zero,
// and the converter refuses an asset where it is not, so the json holds the whole asset.

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/game_index.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"script"};
constexpr std::string_view kFolder = "script/";

// ---------------------------------------------------------------------------------------------------------------------
// The ops
// ---------------------------------------------------------------------------------------------------------------------

// The bytes of each op by its number, the retail op size table at 0x82BF75C0 (ops 0x00 to 0xC3).
constexpr uint32_t kOpSizes[] = {
    8,   32,  16,  16,  16,  8,   8,   8,   72,  72,  80,  16,  8,   16,  152, 8,    // 0x00
    8,   8,   8,   24,  152, 24,  144, 80,  8,   8,   8,   8,   72,  80,  8,   8,    // 0x10
    16,  72,  8,   8,   8,   344, 8,   8,   8,   24,  40,  16,  8,   8,   8,   8,    // 0x20
    8,   16,  8,   8,   72,  8,   72,  8,   8,   8,   16,  8,   8,   16,  16,  8,    // 0x30
    72,  16,  80,  16,  72,  8,   8,   8,   8,   8,   8,   24,  8,   24,  16,  16,   // 0x40
    352, 72,  16,  16,  24,  72,  8,   16,  136, 72,  80,  80,  72,  72,  80,  16,   // 0x50
    8,   24,  8,   8,   48,  16,  72,  16,  72,  16,  80,  72,  72,  72,  8,   8,    // 0x60
    80,  8,   16,  48,  8,   72,  8,   8,   72,  8,   72,  8,   8,   16,  72,  72,   // 0x70
    80,  8,   72,  16,  8,   8,   8,   8,   368, 8,   8,   80,  8,   8,   32,  8,    // 0x80
    72,  8,   8,   8,   72,  72,  8,   72,  16,  72,  8,   16,  16,  72,  80,  80,   // 0x90
    8,   8,   8,   8,   8,   8,   8,   64,  24,  16,  16,  16,  264, 8,   16,  16,   // 0xA0
    16,  24,  32,  8,   8,   16,  16,  88,  24,  8,   16,  16,  16,  8,   24,  8,    // 0xB0
    8,   8,   16,  16,                                                               // 0xC0
};
constexpr uint32_t kOpCount = sizeof(kOpSizes) / sizeof(kOpSizes[0]);
static_assert(kOpCount == 0xC4);

constexpr uint32_t kEnd = 0;

// An op the json names: its number, its name and its operands as "<type> <name>@<offset>;" with the types i32 u32 f32
// aid rgb f32[N] char[N]. The names are the native record's (game/script/script_types.h, kScriptOpNames and the
// members of each op's struct), and the offsets where stage 1's handlers read them.
struct OpLayout {
  uint32_t op;
  std::string_view name;
  std::string_view fields;
};

// clang-format off
constexpr OpLayout kOps[] = {
    {0x01, "Setup_SetBackground", "aid backgroundModelAid@8;aid aStarDataAid@16;i32 requireAStar@24"},
    {0x02, "Setup_CreateSceneController", "aid paramsAid@8"},
    {0x03, "Setup_PreloadStats", "aid statsAid@8"},
    {0x04, "Setup_SetFlags", "u32 flags@8"},
    {0x12, "Actors_Freeze", "i32 actors@4"},
    {0x3A, "Music_StartTune", "u32 audioCue@4;f32 volume@8;i32 muteAmbient@12"},
    {0x3B, "Music_StopTune", ""},
    {0x45, "Music_PlayWalkAbouts", ""},
    {0x4B, "Set_Light_Parameters", "rgb ambientLightColour@4;rgb directionalLightColour@8;f32[3] directionalLightPYR@12"},
    {0x4D, "Misc_SwapObject", "i32 markerId@4;aid paramsAid@8;f32 yawAdd@16"},
    {0x52, "Setup_SetSkyDome", "aid skyDomeModelAid@8"},
    {0x55, "Music_PlayByTag", ""},
    {0x57, "Music_StartAmbientTune", "u32 audioCue@4;f32 volume@8"},
    {0x5D, "Avatar_Activate", "char[64] tag@4"},
    {0x60, "Misc_RemoveObject", "i32 uniqueId@4"},
    {0x62, "Misc_MoveCameraToPoint", "i32 id@4"},
    {0x6E, "Misc_DisableTriggerWalkToDestRegion", "i32 regionId@4"},
    {0x71, "Avatar_Explode", "i32 uniqueId@4"},
    {0x74, "Misc_TellControllers", ""},
    {0x8F, "Set_Shadow_DefaultLightDirection", "f32 angleDeg@4"},
    {0x90, "Actors_RemoveFromScene", "char[64] character@4"},
    {0x98, "Background_SetSwitch", "i32 switchId@4;i32 switchValue@8"},
    {0x9E, "Misc_SetGameFlag", "char[64] flag@4;i32 set@68;i32 reset@72"},
    {0x9F, "Actors_SetSwitch", "char[64] character@4;i32 switchId@68;i32 switchValue@72"},
    {0xA8, "Setup_CreateSceneControllerWithParams", "aid controllerAid@8;aid paramsAid@16"},
    {0xA9, "Setup_SetBackgroundParams", "aid backgroundParamsAid@8"},
    {0xAA, "Setup_SetMarkerAsset", "aid markerAid@8"},
    {0xAB, "Setup_AddWeatherComponent", "aid weatherComponentAid@8"},
    {0xAE, "Execute_ScriptAsset", "aid scriptAid@8"},
    {0xAF, "Set_Fog_Parameters", "rgb fogColour@4;f32 fogOpacity@8"},
    {0xB0, "Set_FogNearFar_Parameters", "f32 fogNearDist@4;f32 fogFarDist@8"},
    {0xB1, "Set_DepthOfField", "f32 nearBoundDistance@4;f32 farBoundDistance@8;f32 nearFocusDistance@12;f32 farFocusDistance@16"},
    {0xB2, "Set_Light2_Parameters", "rgb ambientLightColour@4;rgb modelAmbientLightColour@8;rgb directionalLightColour@12;f32[3] directionalLightPYR@16"},
    {0xB3, "Set_CubeFog_Parameters", "i32 enabled@4"},
    {0xB4, "Setup_SetAppSceneId", "i32 id@4"},
    {0xB5, "Set_Desaturation", "f32 desaturateScalar@4;f32 gainScalar@8;rgb rgb@12"},
    {0xB6, "Setup_DependsOn", "aid dependencyAid@8"},
    {0xB7, "Set_PostParameters", "u32 autoExposure@4;f32 key@8;f32 exposureBase@12;f32 exposureScale@16;f32 adaptationRate@20;f32 luminancePower@24;u32 bloom@28;u32 bloomLevel@32;f32 blurRadius@36;f32 bloomStrength@40;u32 curve@44;f32 unknown48@48;f32[9] curveWeights@52"},
    {0xB8, "Setup_PinataSetGardenSize", "i32 maxWidthOfGarden@4;aid gardenWidth@8;i32 widthOfPerimeter@16;i32 depth@20"},
    {0xB9, "Setup_PinataSetHaveDiggableSurface", "i32 haveDiggableSurface@4"},
    {0xBA, "Setup_PinataSetDefaultGardenDesc", "aid descAid@8"},
    {0xBB, "Setup_PinataSetTimeSpline", "aid timeSplineAid@8"},
    {0xBC, "Setup_PinataUIMasterScene", "aid scriptAid@8"},
    {0xBD, "Setup_PinataUnlockStuff", "i32 unlockBasicsOnly@4"},
    {0xBE, "Setup_PinataSetGardenWidthFromProfile", "aid fallbackWidth@8;aid secondWidth@16"},
    {0xBF, "Setup_PinataSetHaveTables", "i32 haveTables@4"},
    {0xC0, "Setup_PinataRunTutorialOnSceneBegin", ""},
    {0xC1, "Setup_PinataSetGrowthAnims", ""},
    {0xC2, "Setup_PinataRunPinataScript", "aid scriptAid@8"},
    {0xC3, "Setup_PinataSetTimeOfDay", "i32 hours@4;i32 minutes@8;i32 seconds@12"},
};
// clang-format on

enum class Scalar { kU32, kI32, kF32, kAid, kRgb, kChar };

struct Field {
  std::string_view name;
  Scalar scalar = Scalar::kU32;
  uint32_t count = 1;  // floats in a row for f32[N]
  uint32_t width = 4;  // bytes in all
  uint32_t offset = 0;
};

struct Op {
  std::string name;  // the layout's, or "Op_<hex>"
  uint32_t size = 0;
  std::vector<Field> fields;
};

struct Ops {
  std::vector<Op> ops;   // by op number
  std::string problem;   // a layout that does not parse or overlaps: a bug of this file
};

// One "<type> <name>@<offset>" into a field; false when it does not parse.
bool ParseField(std::string_view item, Field& field) {
  const size_t space = item.find(' ');
  const size_t at = item.rfind('@');
  if (space == std::string_view::npos || at == std::string_view::npos || at < space) return false;
  const std::string_view type = item.substr(0, space);
  field.name = item.substr(space + 1, at - space - 1);
  const std::string_view offset = item.substr(at + 1);
  std::from_chars(offset.data(), offset.data() + offset.size(), field.offset);
  if (type == "u32") {
    field.scalar = Scalar::kU32;
  } else if (type == "i32") {
    field.scalar = Scalar::kI32;
  } else if (type == "f32") {
    field.scalar = Scalar::kF32;
  } else if (type == "aid") {
    field.scalar = Scalar::kAid;
    field.width = 8;
  } else if (type == "rgb") {
    field.scalar = Scalar::kRgb;
    field.width = 3;
  } else if (type.starts_with("f32[") && type.ends_with("]")) {
    field.scalar = Scalar::kF32;
    std::from_chars(type.data() + 4, type.data() + type.size() - 1, field.count);
    field.width = 4 * field.count;
  } else if (type.starts_with("char[") && type.ends_with("]")) {
    field.scalar = Scalar::kChar;
    std::from_chars(type.data() + 5, type.data() + type.size() - 1, field.width);
  } else {
    return false;
  }
  return field.width != 0;
}

const Ops& AllOps() {
  static const Ops parsed = [] {
    Ops out;
    out.ops.resize(kOpCount);
    for (uint32_t op = 0; op < kOpCount; ++op) {
      out.ops[op].name = op == kEnd ? std::string("End") : std::format("Op_{:02X}", op);
      out.ops[op].size = kOpSizes[op];
    }
    for (const OpLayout& layout : kOps) {
      Op& op = out.ops[layout.op];
      op.name = layout.name;
      std::vector<bool> covered(op.size, false);
      covered[0] = covered[1] = covered[2] = covered[3] = true;  // the op word
      for (size_t at = 0; at < layout.fields.size();) {
        const size_t end = std::min(layout.fields.find(';', at), layout.fields.size());
        const std::string_view item = layout.fields.substr(at, end - at);
        Field field;
        const bool parsed = ParseField(item, field) && field.offset + field.width <= op.size;
        for (uint32_t i = 0; parsed && i < field.width; ++i) {
          if (covered[field.offset + i] && out.problem.empty()) out.problem = std::format("the op {}'s field {} overlaps another", layout.name, field.name);
          covered[field.offset + i] = true;
        }
        if (!parsed && out.problem.empty()) out.problem = std::format("the op {} does not parse at \"{}\"", layout.name, item);
        op.fields.push_back(field);
        at = end + 1;
      }
    }
    return out;
  }();
  return parsed;
}

// ---------------------------------------------------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------------------------------------------------

using Json = nlohmann::ordered_json;

uint64_t LoadBigU64(const uint8_t* p) { return (uint64_t(LoadBigU32(p)) << 32) | LoadBigU32(p + 4); }

// An f32 as json: the shortest decimal that reads back to the same float, or a value that is not a finite number as
// the string of its bits.
Json FloatJson(uint32_t bits) {
  const float value = std::bit_cast<float>(bits);
  if (!std::isfinite(value)) return std::format("0x{:08x}", bits);
  char text[32];
  const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
  return std::strtod(std::string(text, end).c_str(), nullptr);
}

// One operand of an op as json; false with *why set when its bytes are not what its type holds.
bool FieldJson(const Field& field, const uint8_t* p, const AidNames& aids, Json& out, std::string* why) {
  switch (field.scalar) {
    case Scalar::kU32: out = LoadBigU32(p); return true;
    case Scalar::kI32: out = int32_t(LoadBigU32(p)); return true;
    case Scalar::kF32:
      if (field.count == 1) {
        out = FloatJson(LoadBigU32(p));
      } else {
        out = Json::array();
        for (uint32_t i = 0; i < field.count; ++i) out.push_back(FloatJson(LoadBigU32(p + 4 * i)));
      }
      return true;
    case Scalar::kAid: {
      const uint64_t aid = LoadBigU64(p);
      const auto found = aid != 0 ? aids.find(aid) : aids.end();
      out = aid == 0 ? std::string() : found != aids.end() ? found->second : AidText(aid);
      return true;
    }
    case Scalar::kRgb: out = Json::array({p[0], p[1], p[2]}); return true;
    case Scalar::kChar: {
      const auto end = std::find(p, p + field.width, uint8_t(0));
      if (end == p + field.width || !std::all_of(end, p + field.width, [](uint8_t b) { return b == 0; }) || !std::all_of(p, end, [](uint8_t b) { return b >= 0x20 && b < 0x7F; })) {
        *why = std::format("{}: its bytes are not text ended in zeros", field.name);
        return false;
      }
      out = std::string(p, end);
      return true;
    }
  }
  return false;
}

// What a script's conversion found: its ops as json, how many there are of each op, or why it was refused.
struct Script {
  Json ops = Json::array();
  std::map<std::string, uint32_t> counts;
  std::string problem;
};

Script ConvertScript(std::span<const uint8_t> data, const AidNames& aids) {
  const Ops& ops = AllOps();
  Script script;
  if (!ops.problem.empty()) {
    script.problem = ops.problem;
    return script;
  }
  for (size_t at = 0;;) {
    if (at + 4 > data.size()) {
      script.problem = std::format("the script has no End op (it ends at +0x{:X})", data.size());
      return script;
    }
    const uint32_t number = LoadBigU32(data.data() + at);
    if (number >= ops.ops.size()) {
      script.problem = std::format("the op at +0x{:X} is {:#x}, past the op size table", at, number);
      return script;
    }
    const Op& op = ops.ops[number];
    if (at + op.size > data.size()) {
      script.problem = std::format("the {} op at +0x{:X} runs past the asset's end", op.name, at);
      return script;
    }
    const uint8_t* bytes = data.data() + at;
    std::vector<bool> covered(op.size, false);
    covered[0] = covered[1] = covered[2] = covered[3] = true;
    Json object = {{"op", op.name}};
    for (const Field& field : op.fields) {
      std::string why;
      if (!FieldJson(field, bytes + field.offset, aids, object[std::string(field.name)], &why)) {
        script.problem = std::format("the {} op at +0x{:X}: {}", op.name, at, why);
        return script;
      }
      std::fill(covered.begin() + field.offset, covered.begin() + field.offset + field.width, true);
    }
    for (uint32_t i = 0; i < op.size; ++i) {
      if (!covered[i] && bytes[i] != 0) {
        script.problem = std::format("the {} op at +0x{:X} has a byte no operand names that is not zero (+{})", op.name, at, i);
        return script;
      }
    }
    at += op.size;
    if (number == kEnd) {
      if (at != data.size()) script.problem = std::format("the script ends at +0x{:X}, before the asset's end (+0x{:X})", at, data.size());
      return script;
    }
    ++script.counts[op.name];
    script.ops.push_back(std::move(object));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The converter
// ---------------------------------------------------------------------------------------------------------------------

std::string ScriptFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ScriptFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ScriptFile(work.owner);
  file.asset = work.owner.name;
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("a script caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  const std::span<const uint8_t> data = reader.data();
  Script script = ConvertScript(data, work.aid_names);
  if (!script.problem.empty()) {
    file.problem = std::move(script.problem);
    files.push_back(std::move(file));
    return;
  }
  const size_t count = script.ops.size();
  Json json = {{"asset", work.owner.name}, {"aid", work.owner.aid}};
  json["ops"] = std::move(script.ops);
  const std::string text = json.dump(1) + "\n";
  file.bytes.assign(text.begin(), text.end());
  Json counts = Json::object();
  for (const auto& [name, n] : script.counts) counts[name] = n;
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"ops", count}, {"counts", std::move(counts)}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "ops"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("ops", 0))};
}

// The scripts, their ops and how many of each op.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  uint64_t ops = 0, bytes = 0;
  for (const OutputRecord* record : outputs) {
    ops += record->facts.value("ops", 0);
    bytes += record->facts.value("size", 0);
    if (const auto found = record->facts.find("counts"); found != record->facts.end() && found->is_object()) {
      for (const auto& [name, count] : found->items()) counts[name] += count.get<uint64_t>();
    }
  }
  summary.lines.push_back(std::format("Scripts: {} scripts, {} ops of {} kinds, {} bytes", outputs.size(), ops, counts.size(), bytes));
  summary.notes_title = "script ops (uses)";
  for (const auto& [name, count] : counts) summary.notes.push_back(std::format("{}: {}", name, count));
}

}  // namespace

extern const Converter kScriptConverter;
const Converter kScriptConverter{
    .name = "script",
    .option = "scripts",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"script.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install

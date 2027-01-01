// The pinata script converter (docs/native_install.md 10.4, Scriptpinata): the 169 pinata script assets,
// aid_scriptpinata_<name>, each to one json file, content/scriptpinata/<name>.json. A pinata script is what the
// tutorial, the challenges and the awards run (game/pinatascript): a list of commands the script system steps through,
// each an opcode and its members (game/pinatascript/pinatascript_callback_types.h, whose records name them; the native
// record is pinatascript::pinatascriptAsset_s).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of commands, each
// its size without its padding (+0, the beta PDB's sizeOf, which the game does not read), its opcode (+4) and its
// members, the next command at the opcode's size
// on (the opcode table at 0x82BBBA08), ended by a command of opcode 0 (8 bytes). The members are the records' (words
// signed or unsigned as the record has them, floats, an 8 byte aid as its asset's name, a 32 byte name or a 64 or 128
// byte text up to its zero). The json keeps the commands in order, one a line, each its opcode by name and its members
// by name (the end command is not written):
//
//   {"asset": "aid_scriptpinata_pinata_awards_shop_builder", "aid": "...", "commands": [
//    {"op": "Player_CheckStatValue", "stat": 9010, "compare": 0, "value": 1, "useLocal": 0}
//   ]}
//
// Refused: an opcode past the table, a command past the asset's end, a size word shorter than the header or longer than
// the opcode's size, a byte no member holds that is not zero (the records' padding included), commands not ending in an
// end command at the asset's last byte. The size word is not installed: the opcode gives the record.

#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"
#include "game/pinatascript/pinatascript_opcode_names.h"

namespace detip::install {

namespace pinatascript = detip::native::pinatascript;

namespace {

using fields::Field;
using fields::Json;
using fields::Scalar;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"scriptpinata"};
constexpr std::string_view kFolder = "scriptpinata/";

constexpr uint32_t kHeadBytes = 8;   // the size word and the opcode
constexpr uint32_t kNameBytes = 32;  // a reference's name, a label (pinatascriptLabel_s)
constexpr uint32_t kTextBytes = 128;
constexpr uint32_t kStrategyBytes = 64;

// The members of each record (pinatascript_callback_types.h), by its names.
constexpr Field kWord[] = {{"value", Scalar::kU32, 8}, {"second", Scalar::kU32, 12}};
constexpr Field kFloat[] = {{"value", Scalar::kF32, 8}};
constexpr Field kAidOnly[] = {{"aid", Scalar::kAid, 8}};
constexpr Field kName[] = {{"name", Scalar::kText, 8, kNameBytes}};
constexpr Field kNameWords[] = {{"name", Scalar::kText, 8, kNameBytes}, {"first", Scalar::kU32, 40}, {"second", Scalar::kU32, 44}};
constexpr Field kTriggerCharacter[] = {{"name", Scalar::kText, 8, kNameBytes}, {"character", Scalar::kU32, 40}, {"line", Scalar::kAid, 48}, {"automatic", Scalar::kU32, 56}, {"keepOpen", Scalar::kU32, 60}, {"timed", Scalar::kU32, 64}, {"dismissable", Scalar::kU32, 68}, {"viewedCancelled", Scalar::kU32, 72}, {"answer", Scalar::kU32, 76}, {"returnMode", Scalar::kU32, 80}, {"unknown_54", Scalar::kU32, 84}, {"speaker", Scalar::kText, 88, kNameBytes}, {"subject", Scalar::kText, 120, kNameBytes}};
constexpr Field kAddPhrase[] = {{"name", Scalar::kText, 8, kNameBytes}, {"phrase", Scalar::kText, 40, kTextBytes}, {"repetitions", Scalar::kU32, 168}, {"priority", Scalar::kU32, 172}, {"strategy", Scalar::kText, 176, kStrategyBytes}, {"type", Scalar::kU32, 240}};
constexpr Field kStrategy[] = {{"name", Scalar::kText, 8, kNameBytes}, {"strategy", Scalar::kText, 40, kStrategyBytes}};
constexpr Field kTalkToPlayer[] = {{"name", Scalar::kText, 8, kNameBytes}, {"keepStrategy", Scalar::kU32, 40}, {"speech", Scalar::kText, 44, kTextBytes}, {"strategy", Scalar::kText, 172, kStrategyBytes}, {"first", Scalar::kU32, 236}, {"second", Scalar::kU32, 240}};
constexpr Field kTargetInGroup1083[] = {{"tag", Scalar::kI32, 8}, {"group", Scalar::kAid, 16}};
constexpr Field kTargetInGroup1105[] = {{"tag", Scalar::kI32, 8}, {"group", Scalar::kAid, 16}, {"flagged", Scalar::kU32, 24}};
constexpr Field kPlayOneShot[] = {{"cue", Scalar::kText, 8, kTextBytes}, {"volume", Scalar::kF32, 136}};
constexpr Field kAvatarPlace[] = {{"name", Scalar::kText, 8, kNameBytes}, {"tag", Scalar::kI32, 40}, {"x", Scalar::kF32, 44}, {"y", Scalar::kF32, 48}, {"z", Scalar::kF32, 52}, {"yaw", Scalar::kI32, 56}, {"age", Scalar::kF32, 60}, {"owner", Scalar::kU32, 64}, {"value", Scalar::kU32, 68}};
constexpr Field kAvatarSetPosition[] = {{"name", Scalar::kText, 8, kNameBytes}, {"x", Scalar::kF32, 40}, {"y", Scalar::kF32, 44}, {"z", Scalar::kF32, 48}, {"yaw", Scalar::kI32, 52}};
constexpr Field kCursorCheckCarrying[] = {{"tag", Scalar::kI32, 8}, {"tagClass", Scalar::kI32, 12}, {"byClass", Scalar::kU32, 16}};
constexpr Field kCursorCheck[] = {{"tag", Scalar::kI32, 8}, {"tagClass", Scalar::kI32, 12}, {"byClass", Scalar::kU32, 16}, {"testResidency", Scalar::kU32, 20}, {"residency", Scalar::kU32, 24}, {"maturity", Scalar::kI32, 28}, {"canMate", Scalar::kI32, 32}, {"memories", Scalar::kI32, 36}};
constexpr Field kCursorCheckTarget[] = {{"tag", Scalar::kI32, 8}, {"tagClass", Scalar::kI32, 12}, {"byClass", Scalar::kU32, 16}, {"testTool", Scalar::kU32, 20}, {"tool", Scalar::kU32, 24}, {"testResidency", Scalar::kU32, 28}, {"residency", Scalar::kU32, 32}, {"maturity", Scalar::kI32, 36}, {"canMate", Scalar::kI32, 40}, {"memories", Scalar::kI32, 44}};
constexpr Field kCameraParams[] = {{"setPitch", Scalar::kU32, 8}, {"pitch", Scalar::kF32, 12}, {"setHeight", Scalar::kU32, 16}, {"height", Scalar::kF32, 20}, {"setDistance", Scalar::kU32, 24}, {"distance", Scalar::kF32, 28}, {"setYaw", Scalar::kU32, 32}, {"yaw", Scalar::kF32, 36}};
constexpr Field kCursorSetPosition[] = {{"x", Scalar::kF32, 8}, {"y", Scalar::kF32, 12}, {"z", Scalar::kF32, 16}, {"yaw", Scalar::kI32, 20}};
constexpr Field kCutscenePlay[] = {{"cutscene", Scalar::kAid, 8}, {"cue", Scalar::kText, 16, kTextBytes}, {"volume", Scalar::kF32, 144}, {"setupCamera", Scalar::kU32, 148}};
constexpr Field kSetAvatarFlagged[] = {{"flagged", Scalar::kU32, 8}, {"tag", Scalar::kI32, 12}, {"tagClass", Scalar::kI32, 16}, {"byClass", Scalar::kU32, 20}, {"attributeA", Scalar::kU32, 24}, {"attributeB", Scalar::kU32, 28}, {"maturity", Scalar::kI32, 32}, {"mating", Scalar::kI32, 36}, {"mode", Scalar::kI32, 40}};
constexpr Field kShowClosestPinataInfo[] = {{"tag", Scalar::kI32, 8}, {"tagClass", Scalar::kI32, 12}, {"byClass", Scalar::kU32, 16}, {"attributeA", Scalar::kU32, 20}, {"attributeB", Scalar::kU32, 24}, {"maturity", Scalar::kI32, 28}, {"mating", Scalar::kI32, 32}, {"mode", Scalar::kI32, 36}};
constexpr Field kIfEnd[] = {{"action", Scalar::kU32, 8}, {"subroutine", Scalar::kAid, 16}, {"label", Scalar::kText, 24, kNameBytes}};
constexpr Field kWaitStart[] = {{"timed", Scalar::kU32, 8}, {"time", Scalar::kF32, 12}};
constexpr Field kTagClassCount[] = {{"location0", Scalar::kU32, 8}, {"location1", Scalar::kU32, 12}, {"location2", Scalar::kU32, 16}, {"tagClass", Scalar::kI32, 20}, {"value0", Scalar::kU32, 24}, {"value1", Scalar::kU32, 28}, {"value2", Scalar::kU32, 32}, {"compare", Scalar::kU32, 36}, {"wanted", Scalar::kU32, 40}};
constexpr Field kTagCount[] = {{"location0", Scalar::kU32, 8}, {"location1", Scalar::kU32, 12}, {"location2", Scalar::kU32, 16}, {"tag", Scalar::kI32, 20}, {"value0", Scalar::kU32, 24}, {"value1", Scalar::kU32, 28}, {"value2", Scalar::kU32, 32}, {"attributeA", Scalar::kU32, 36}, {"kindB", Scalar::kI32, 40}, {"kindC", Scalar::kI32, 44}, {"compare", Scalar::kU32, 48}, {"wanted", Scalar::kU32, 52}};
constexpr Field kTagGroupCount[] = {{"location0", Scalar::kU32, 8}, {"location1", Scalar::kU32, 12}, {"location2", Scalar::kU32, 16}, {"group", Scalar::kAid, 24}, {"value0", Scalar::kU32, 32}, {"value1", Scalar::kU32, 36}, {"value2", Scalar::kU32, 40}, {"compare", Scalar::kU32, 44}, {"wanted", Scalar::kU32, 48}};
constexpr Field kCheckStatValue[] = {{"stat", Scalar::kU32, 8}, {"compare", Scalar::kU32, 12}, {"value", Scalar::kU32, 16}, {"useLocal", Scalar::kU32, 20}};
constexpr Field kRandomStat[] = {{"stat", Scalar::kU32, 8}, {"low", Scalar::kU32, 12}, {"high", Scalar::kU32, 16}};
constexpr Field kMaskStat[] = {{"stat", Scalar::kU32, 8}, {"value", Scalar::kU32, 12}, {"operation", Scalar::kU32, 16}};
constexpr Field kModifyStat[] = {{"stat", Scalar::kU32, 8}, {"operation", Scalar::kU32, 12}, {"useLocal", Scalar::kU32, 16}};
constexpr Field kCheckTime[] = {{"hours", Scalar::kI32, 8}, {"minutes", Scalar::kI32, 12}, {"seconds", Scalar::kI32, 16}, {"useDay", Scalar::kU32, 20}, {"day", Scalar::kU32, 24}};
constexpr Field kForceTime[] = {{"hours", Scalar::kI32, 8}, {"minutes", Scalar::kI32, 12}, {"seconds", Scalar::kI32, 16}};
constexpr Field kPlayLocVideo[] = {{"aid", Scalar::kText, 8, kTextBytes}, {"skippable", Scalar::kU32, 136}};
constexpr Field kPlayVideo[] = {{"name", Scalar::kText, 8, kTextBytes}};
constexpr Field kSetInterface[] = {{"showMenu125", Scalar::kU32, 8}, {"showMenu136", Scalar::kU32, 12}, {"showMarker", Scalar::kU32, 16}, {"showMenu126", Scalar::kU32, 20}};
constexpr Field kCutsceneCamera[] = {{"cutscene", Scalar::kAid, 8}, {"cue", Scalar::kText, 16, kTextBytes}, {"volume", Scalar::kF32, 144}, {"caption", Scalar::kText, 148, kTextBytes}};
// Opcode 72's six words: its handler always answers "not yet" and reads none of them, so they keep plain names.
constexpr Field kWords72[] = {{"word0", Scalar::kU32, 8}, {"word1", Scalar::kU32, 12}, {"word2", Scalar::kU32, 16}, {"word3", Scalar::kU32, 20}, {"word4", Scalar::kU32, 24}, {"word5", Scalar::kU32, 28}};
constexpr Field kShowPip[] = {{"speaker", Scalar::kU32, 8}, {"keepOpen", Scalar::kU32, 12}, {"cancelOpen", Scalar::kU32, 16}, {"pip", Scalar::kAid, 24}};

// An opcode: its size and its members. Indexed by the opcode; its name is kPinataScriptOpcodeNames' (its handler's).
struct Opcode {
  uint32_t bytes;
  std::span<const Field> fields;
};
constexpr Opcode kOpcodes[] = {
    {8, {}},                       // 0 End
    {40, kName},                   // 1 Alert_CheckGuideDone
    {40, kName},                   // 2 Alert_CheckOpened
    {40, kName},                   // 3 Alert_CheckClosed
    {40, kName},                   // 4 Alert_CheckViewed
    {48, kNameWords},              // 5 Alert_ShowGuide
    {152, kTriggerCharacter},      // 6 Alert_TriggerCharacter
    {8, {}},                       // 7 Actor_ActivateSeedos
    {48, kNameWords},              // 8 Actor_AddLabelForDedos
    {248, kAddPhrase},             // 9 Actor_AddPhrase
    {48, kNameWords},              // 10 Actor_CheckBodyFlag
    {48, kNameWords},              // 11 Actor_ClearSpeechbank
    {48, kNameWords},              // 12 Actor_EnableRandomGossip
    {48, kNameWords},              // 13 Actor_ModifyAbility
    {40, kName},                   // 14 Actor_ResetSpeechEvents
    {104, kStrategy},              // 15 Actor_SetStrategy
    {48, kNameWords},              // 16 Actor_SetClearBodyFlag
    {104, kStrategy},              // 17 Actor_SetNextStrategy
    {16, kWord},                   // 18 Actor_SetHelperGivePropStrategyProp
    {248, kTalkToPlayer},          // 19 Actor_TalkToPlayer
    {24, kTargetInGroup1083},      // 20 Search_CheckTargetInGroup1083
    {32, kTargetInGroup1105},      // 21 Search_CheckTargetInGroup1105
    {8, {}},                       // 22 Tag_CheckTag73Unusable
    {144, kPlayOneShot},           // 23 Audio_PlayOneShot
    {16, kWord},                   // 24 Audio_SetAmbient
    {40, kName},                   // 25 Avatar_CheckExists
    {80, kAvatarPlace},            // 26 Avatar_Place
    {56, kAvatarSetPosition},      // 27 Avatar_SetPosition
    {48, kNameWords},              // 28 Avatar_SetSaveRef
    {8, {}},                       // 29 Builder_CheckOnCall
    {40, kName},                   // 30 Builder_NotifyHouseBlock
    {8, {}},                       // 31 Bundles_ReleaseLoadUnit
    {16, kWord},                   // 32 Cursor_SendCrate
    {24, kCursorCheckCarrying},    // 33 Cursor_CheckCarrying
    {8, {}},                       // 34 Cursor_CheckBusy
    {8, {}},                       // 35 Cursor_CheckCameraBlending
    {40, kCursorCheck},            // 36 Cursor_CheckHeld
    {48, kCursorCheckTarget},      // 37 Cursor_CheckTarget
    {16, kWord},                   // 38 Cursor_CheckTool
    {16, kWord},                   // 39 Cursor_CheckToolVariant
    {40, kCursorCheck},            // 40 Cursor_CheckPickedUp
    {8, {}},                       // 41 Cursor_ClearAllLocks
    {16, kWord},                   // 42 Cursor_HotSwapTool
    {16, kWord},                   // 43 Cursor_OpenTool
    {48, kNameWords},              // 44 Cursor_PickupAvatar
    {8, {}},                       // 45 Cursor_PopLocks
    {8, {}},                       // 46 Cursor_PushLocks
    {8, {}},                       // 47 Cursor_ResetSimpleCamera
    {40, kCameraParams},           // 48 Cursor_SetCameraParams
    {16, kWord},                   // 49 Cursor_SetClearLocks
    {24, kCursorSetPosition},      // 50 Cursor_SetPosition
    {8, {}},                       // 51 Cursor_CheckCursorInGarden
    {16, kWord},                   // 52 Cutscene_AddAnimals
    {8, {}},                       // 53 Cutscene_CheckIsComplete
    {152, kCutscenePlay},          // 54 Cutscene_Play
    {16, kWord},                   // 55 Cutscene_RemoveAnimals
    {272, {}},                     // 56 Op_56 no handler
    {16, kWord},                   // 57 Op_57 no handler
    {48, kSetAvatarFlagged},       // 58 Flagging_SetAvatarFlagged
    {8, {}},                       // 59 Flagging_ClearAllFlags
    {16, kAidOnly},                // 60 FlowControl_CallSubroutine
    {56, kIfEnd},                  // 61 FlowControl_IfEnd
    {8, {}},                       // 62 FlowControl_IfStart
    {40, kName},                   // 63 FlowControl_Goto
    {40, kName},                   // 64 FlowControl_Label
    {16, kAidOnly},                // 65 FlowControl_NestScript
    {16, kFloat},                  // 66 FlowControl_Sleep
    {8, {}},                       // 67 FlowControl_WaitEnd
    {8, {}},                       // 68 FlowControl_WaitOneTick
    {16, kWaitStart},              // 69 FlowControl_WaitStart
    {16, kWord},                   // 70 Garden_AddBackgroundProps
    {8, {}},                       // 71 Garden_AddMarkerList
    {32, kWords72},                // 72 Op_72 a condition that never holds
    {48, kTagClassCount},          // 73 Garden_CheckTagClassCount
    {56, kTagCount},               // 74 Garden_CheckTagCount
    {56, kTagGroupCount},          // 75 Garden_CheckTagGroupCount
    {16, kWord},                   // 76 Scene_CheckCondition
    {16, kAidOnly},                // 77 Garden_SetWidth
    {8, {}},                       // 78 Condition_Or
    {8, {}},                       // 79 Condition_And
    {8, {}},                       // 80 Condition_Not
    {16, kWord},                   // 81 Player_CheckActivity
    {8, {}},                       // 82 Player_CheckJustForFun
    {16, kWord},                   // 83 Player_CheckStatMask
    {24, kCheckStatValue},         // 84 Player_CheckStatValue
    {16, kWord},                   // 85 Player_CopyStatValue
    {16, kWord},                   // 86 Player_GiveCredits
    {24, kRandomStat},             // 87 Player_GenerateRandomStatValue
    {24, kMaskStat},               // 88 Player_MaskStatValue
    {16, kWord},                   // 89 Player_ModifyExperiencePoints
    {24, kModifyStat},             // 90 Player_ModifyStatValue
    {16, kWord},                   // 91 Player_SetPointsValid
    {8, {}},                       // 92 Player_WipeProfile
    {8, {}},                       // 93 Save_Autosave
    {40, kName},                   // 94 Save_Checkpoint
    {16, kWord},                   // 95 Scene_CheckActiveSceneId
    {8, {}},                       // 96 Scene_GoToFrontend
    {16, kWord},                   // 97 Time_CheckDaysPassed
    {32, kCheckTime},              // 98 Time_CheckTime
    {16, kWord},                   // 99 Time_EnableRealTime
    {24, kForceTime},              // 100 Time_ForceTime
    {16, kFloat},                  // 101 Time_SetScale
    {16, kFloat},                  // 102 Timer_Set
    {8, {}},                       // 103 Timer_CheckExpired
    {40, kName},                   // 104 Tinker_MarkForTinkering
    {8, {}},                       // 105 UI_CheckVideoFinished
    {8, {}},                       // 106 UI_ClearAllButtonFlashes
    {8, {}},                       // 107 UI_CloseScene
    {16, kWord},                   // 108 UI_MakeButtonFlash
    {16, kWord},                   // 109 UI_EnableStarMenuItemCloud
    {144, kPlayLocVideo},          // 110 UI_PlayLocVideo
    {136, kPlayVideo},             // 111 UI_PlayVideo
    {40, kName},                   // 112 UI_SetGuideText
    {24, kSetInterface},           // 113 UI_SetInterface
    {16, kWord},                   // 114 UI_SetStarMenuCloudsEnabled
    {40, kShowClosestPinataInfo},  // 115 UI_ShowClosestPinataInfo
    {280, kCutsceneCamera},        // 116 UI_ShowCutsceneRemoteCamera
    {32, kShowPip},                // 117 UI_ShowPip
    {16, kWord},                   // 118 UI_StopButtonFlash
};
constexpr uint32_t kEndOpcode = 0;
static_assert(std::size(kOpcodes) == std::size(pinatascript::kPinataScriptOpcodeNames));

std::string ScriptFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ScriptFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ScriptFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a pinata script caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> commands;
  nlohmann::json counts = nlohmann::json::object();
  size_t at = 0;
  for (;;) {
    if (at + kHeadBytes > data.size()) return fail(std::format("its command at +{} runs past its {} bytes", at, data.size()));
    const uint32_t code = LoadBigU32(data.data() + at + 4);
    if (code >= std::size(kOpcodes)) return fail(std::format("its command at +{} has opcode {}, past the table", at, code));
    const Opcode& opcode = kOpcodes[code];
    const std::string_view name = pinatascript::kPinataScriptOpcodeNames[code];
    if (at + opcode.bytes > data.size()) return fail(std::format("its {} command at +{} runs past its {} bytes", name, at, data.size()));
    const std::span<const uint8_t> command = data.subspan(at, opcode.bytes);
    std::string why;
    const uint32_t sizeOf = LoadBigU32(command.data());
    if (sizeOf < kHeadBytes || sizeOf > opcode.bytes) return fail(std::format("its {} command at +{} gives its size as {}, the opcode's is {}", name, at, sizeOf, opcode.bytes));
    if (!fields::RestZero(opcode.fields, command, kHeadBytes, &why)) return fail(std::format("its {} command at +{}: {}", name, at, why));
    if (code == kEndOpcode) {
      if (at + opcode.bytes != data.size()) return fail(std::format("its end command at +{} is not at its end ({} bytes)", at, data.size()));
      break;
    }
    Json object = {{"op", name}};
    if (!fields::Write(opcode.fields, command, work.aid_names, object, &why)) return fail(std::format("its {} command at +{}: {}", name, at, why));
    commands.push_back(std::move(object));
    const std::string key(name);
    counts[key] = counts.value(key, uint64_t(0)) + 1;
    at += opcode.bytes;
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"commands", commands}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"commands", commands.size()}, {"opcodes", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "commands"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("commands", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t total = 0;
  uint32_t used = 0;
  for (const std::string_view opcodeName : pinatascript::kPinataScriptOpcodeNames) {
    const std::string name(opcodeName);
    uint64_t count = 0;
    for (const OutputRecord* record : outputs) {
      const auto opcodes = record->facts.find("opcodes");
      if (opcodes != record->facts.end()) count += opcodes->value(name, uint64_t(0));
    }
    total += count;
    used += count != 0 ? 1 : 0;
  }
  summary.lines.push_back(std::format("Pinata scripts: {} assets, {} commands of {} opcodes", outputs.size(), total, used));
}

}  // namespace

extern const Converter kScriptPinataConverter;
const Converter kScriptPinataConverter{
    .name = "scriptpinata",
    .option = "scriptpinatas",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"scriptpinata.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install

// The actor goals converter (docs/native_install.md 10.4, Actorgoals): the 14 mind script assets, aid_actorgoals_<name>,
// each to one json file, content/actorgoals/<name>.json. A mind script is a run of goals a mind adds to its goal list
// (actorMindScriptBegin and actorMindScriptPush, game/actor/actor_mind/actor_mind_script.cpp): how an animal lands,
// gets standing, walks a meander step, how a helper opens a gate. The native record is actor::actorMindScriptAsset_s
// (game/actor/actor_mind_goal_types.h).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of goals, each its
// size (+0, a halfword, the head included), two zero bytes, its goal type's name (+4, 64 bytes, an actorMindGoalId_e
// name) and its settings (+68, the goal type's extra structure as the guest lays it out), the next goal at its size on,
// ended by the null goal (actorMindGoalId_Null, 72 bytes). The json keeps the goals in order, one a line, each its goal
// type by name (without the actorMindGoalId_ prefix) and its settings by the extra structure's member names (the end goal
// is not written):
//
//   {"asset": "aid_actorgoals_pinata_closegate", "aid": "...", "goals": [
//    {"goal": "GoToStateUsingButtons", "transitionDb": "supportPinataActorStateTransition_CloseGate"},
//    {"goal": "Wait", "timeMin": 1.0, "timeMax": 1.0}
//   ]}
//
// Refused: a goal type this converter has no settings for (the goal types the retail scripts use are here), a goal
// whose size is not its type's, a goal past the asset's end, a byte no member holds that is not zero (a guest pointer
// among the settings included), and goals not ending in the null goal. One retail script (tiptoetowalk) has a second
// null goal after its end; the bytes after the end goal must be null goals, which no reader reaches.

#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Field;
using fields::Json;
using fields::Scalar;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"actorgoals"};
constexpr std::string_view kFolder = "actorgoals/";

constexpr uint32_t kHeadBytes = 68;  // the size, two zero bytes and the goal type's name
constexpr uint32_t kNameBytes = 64;
constexpr uint32_t kScriptNameBytes = 48;  // a script's, a flag's name
constexpr uint32_t kTransitionBytes = 64;  // a transition database's name
constexpr std::string_view kGoalPrefix = "actorMindGoalId_";
constexpr std::string_view kEndGoal = "Null";

// The settings of each goal type the scripts use, at their offsets in the goal's record (the extra structure from +68).
constexpr Field kTakeOff[] = {{"getFlyingQuick", Scalar::kU32, 68}};
constexpr Field kLandAtTarget[] = {{"goalTime", Scalar::kF32, 68}, {"type", Scalar::kI32, 72}, {"flyRegion", Scalar::kI32, 76}, {"filterType", Scalar::kI32, 84}, {"timeOutTimer", Scalar::kF32, 88}, {"cosAngleTolerance", Scalar::kF32, 92}, {"noLand", Scalar::kU32, 96}};
constexpr Field kLandAnywhere[] = {{"goalTime", Scalar::kF32, 68}, {"type", Scalar::kI32, 72}, {"flyRegion", Scalar::kI32, 76}, {"timeOutTimer", Scalar::kF32, 80}, {"runOnlyIfLastGoalFailed", Scalar::kU32, 84}, {"canLandOnReluctantSurface", Scalar::kU32, 88}};
constexpr Field kGoToStateUsingButtons[] = {{"transitionDb", Scalar::kText, 68, kTransitionBytes}};
constexpr Field kClimbAround[] = {{"direction", Scalar::kI32, 68}, {"postEscapeDirection", Scalar::kI32, 72}, {"desiredNode", Scalar::kI32, 76}, {"stopMinTime", Scalar::kF32, 80}, {"stopMaxTime", Scalar::kF32, 84}};
constexpr Field kGenerateRandomDestination[] = {{"distMin", Scalar::kF32, 68}, {"distMax", Scalar::kF32, 72}, {"relativeToSetupPosition", Scalar::kU32, 76}};
constexpr Field kWalkToDestination[] = {{"rndFracTopSpeedMin", Scalar::kF32, 68}, {"rndFracTopSpeedMax", Scalar::kF32, 72}, {"distThreshold", Scalar::kF32, 76}, {"distBeforeDecel", Scalar::kF32, 80}, {"urgency", Scalar::kF32, 84}, {"ignoreUnsafeDest", Scalar::kU32, 88}, {"dontRunIfLastGoalFailed", Scalar::kU32, 92}};
constexpr Field kWaitForFlag[] = {{"flag", Scalar::kText, 68, kScriptNameBytes}, {"value", Scalar::kI32, 116}};
constexpr Field kWalkToDestinationSurfaceAware[] = {{"reluctantSurfaceScript", Scalar::kText, 68, kScriptNameBytes}, {"preferredSurfaceScript", Scalar::kText, 116, kScriptNameBytes}, {"openGateScript", Scalar::kText, 164, kScriptNameBytes}, {"isPlayerDirected", Scalar::kU32, 212}, {"initWalkToCommonUsingSoftwareDefaults", Scalar::kU32, 216}, {"failIfDestinationOccupied", Scalar::kU32, 220}, {"ignoreActorOccupancy", Scalar::kU32, 224}, {"rndFracTopSpeedMin", Scalar::kF32, 228}, {"rndFracTopSpeedMax", Scalar::kF32, 232}, {"distThreshold", Scalar::kF32, 236}, {"distBeforeDecel", Scalar::kF32, 240}, {"urgency", Scalar::kF32, 244}, {"ignoreUnsafeDest", Scalar::kU32, 248}};
constexpr Field kClearGoalsIfExitStatus[] = {{"exitStatus", Scalar::kI32, 68}};
constexpr Field kGetWalking[] = {{"allowTiptoe", Scalar::kU32, 68}, {"getWalkingQuick", Scalar::kU32, 72}};
constexpr Field kSimulateButtonPressWithAbort[] = {{"buttons", Scalar::kI32, 68}};
constexpr Field kWait[] = {{"timeMin", Scalar::kF32, 68}, {"timeMax", Scalar::kF32, 72}};

// A goal type: its name (without the prefix), its record's size and its settings. A goal of no settings still has a
// zero word where its extra structure's would be.
struct GoalType {
  std::string_view name;
  uint32_t bytes;
  std::span<const Field> fields;
};
constexpr GoalType kGoalTypes[] = {
    {"Null", 72, {}},
    {"ClearGoalsIfExitStatus", 72, kClearGoalsIfExitStatus},
    {"ClimbAround", 88, kClimbAround},
    {"GenerateRandomDestination", 80, kGenerateRandomDestination},
    {"GetFlying", 72, kTakeOff},
    {"GetStanding", 72, {}},
    {"GetStandingQuick", 72, {}},
    {"GetWalking", 76, kGetWalking},
    {"GoToStateUsingButtons", 132, kGoToStateUsingButtons},
    {"LandAnywhere", 92, kLandAnywhere},
    {"LandAtTarget", 100, kLandAtTarget},
    {"LandImmediately", 72, {}},
    {"MeanderWait", 72, {}},
    {"PopDestinationPosition", 72, {}},
    {"SimulateButtonPressWithAbort", 72, kSimulateButtonPressWithAbort},
    {"TakeOff", 72, kTakeOff},
    {"Wait", 76, kWait},
    {"WaitForFlag", 120, kWaitForFlag},
    {"WalkToDestination", 96, kWalkToDestination},
    {"WalkToDestinationSurfaceAware", 252, kWalkToDestinationSurfaceAware},
};

// The goal type a goal's name gives, null when it is none of kGoalTypes.
const GoalType* GoalTypeOf(std::string_view name) {
  if (!name.starts_with(kGoalPrefix)) return nullptr;
  name.remove_prefix(kGoalPrefix.size());
  for (const GoalType& type : kGoalTypes) {
    if (type.name == name) return &type;
  }
  return nullptr;
}

std::string GoalsFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({GoalsFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = GoalsFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an actor goals caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> goals;
  nlohmann::json counts = nlohmann::json::object();
  bool ended = false;
  size_t at = 0;
  while (at < data.size()) {
    if (at + kHeadBytes > data.size()) return fail(std::format("its goal at +{} runs past its {} bytes", at, data.size()));
    const uint32_t size = (uint32_t(data[at]) << 8) | data[at + 1];
    std::string name;
    if (!fields::TextOf(data.subspan(at + 4, kNameBytes), &name)) return fail(std::format("its goal at +{} has a name that is not text ended in zeros", at));
    const GoalType* type = GoalTypeOf(name);
    if (type == nullptr) return fail(std::format("its goal at +{} is {}, a goal type this converter has no settings for", at, name));
    if (size != type->bytes || at + size > data.size()) return fail(std::format("its {} goal at +{} is {} bytes, its type's {} (the asset's {})", type->name, at, size, type->bytes, data.size()));
    const std::span<const uint8_t> goal = data.subspan(at, size);
    std::string why;
    if (data[at + 2] != 0 || data[at + 3] != 0) return fail(std::format("its {} goal at +{} has bytes +2 and +3 set", type->name, at));
    if (!fields::RestZero(type->fields, goal, kHeadBytes, &why)) return fail(std::format("its {} goal at +{}: {}", type->name, at, why));
    at += size;
    if (type->name == kEndGoal) {
      ended = true;
      continue;
    }
    if (ended) return fail(std::format("a {} goal at +{} follows its end goal", type->name, at - size));
    Json object = {{"goal", type->name}};
    if (!fields::Write(type->fields, goal, work.aid_names, object, &why)) return fail(std::format("its {} goal at +{}: {}", type->name, at - size, why));
    goals.push_back(std::move(object));
    const std::string key(type->name);
    counts[key] = counts.value(key, uint64_t(0)) + 1;
  }
  if (!ended) return fail("its goals do not end in the null goal");

  file.bytes = fields::Document(work.owner, Json::object(), {{"goals", goals}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"goals", goals.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "goals"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("goals", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t total = 0;
  uint32_t used = 0;
  for (const GoalType& type : kGoalTypes) {
    const std::string name(type.name);
    uint64_t count = 0;
    for (const OutputRecord* record : outputs) {
      const auto types = record->facts.find("types");
      if (types != record->facts.end()) count += types->value(name, uint64_t(0));
    }
    total += count;
    used += count != 0 ? 1 : 0;
  }
  summary.lines.push_back(std::format("Actor goals: {} assets, {} goals of {} goal types", outputs.size(), total, used));
}

}  // namespace

extern const Converter kActorGoalsConverter;
const Converter kActorGoalsConverter{
    .name = "actorgoals",
    .option = "actorgoals",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"actorgoals.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install

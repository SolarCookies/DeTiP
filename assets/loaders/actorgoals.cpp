// The actor goals loader: a mind script asset (aid_actorgoals_<name>), installed as content/actorgoals/<name>.json by
// the installer's actor goals converter (install/converters/actorgoals.cpp, docs/native_install.md 10.4), given to
// the game as the native record actor::actorMindScriptAsset_s (game/actor/actor_mind_goal_types.h): its goals in order,
// each its goal type and its settings, the goal type's native extra structure with its members read by name.
//
// The json's "goals": each {"goal": <the goal type's name without actorMindGoalId_>, <its settings>}. A goal of a type
// this loader has no settings for, one lacking a member, or text too long for its member is refused, naming it.

#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/actor/actor_mind_goal_types.h"

namespace detip::native::assets {

namespace {

using actor::actorMindScriptGoal_s;
using actor::actorMindScriptGoalSettings_u;

void ReadWalkTo(records::Json& fields, actor::actorMindGoal_WalkTo_Common_s& walkTo) {
  fields.Read("rndFracTopSpeedMin", walkTo.rndFracTopSpeed.min);
  fields.Read("rndFracTopSpeedMax", walkTo.rndFracTopSpeed.max);
  fields.Read("distThreshold", walkTo.distThreshold);
  fields.Read("distBeforeDecel", walkTo.distBeforeDecel);
  fields.Read("urgency", walkTo.urgency);
  fields.Read("ignoreUnsafeDest", walkTo.ignoreUnsafeDest);
}

void ReadFlyAround(records::Json& fields, actor::actorMindGoal_FlyAround_Extra_s& flyAround) {
  fields.Read("goalTime", flyAround._common.goalTime);
  fields.Read("type", flyAround.type);
  fields.Read("flyRegion", flyAround.flyRegion);
}

void ReadNothing(records::Json&, actorMindScriptGoalSettings_u&) {}

void ReadTakeOff(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  fields.Read("getFlyingQuick", settings.takeOff.getFlyingQuick);
}

void ReadLandAtTarget(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  actor::actorMindGoal_LandAtTarget_Extra_s& extra = settings.landAtTarget;
  ReadFlyAround(fields, extra._common);
  fields.Read("filterType", extra.filterType);
  fields.Read("timeOutTimer", extra.timeOutTimer);
  fields.Read("cosAngleTolerance", extra.cosAngleTolerance);
  fields.Read("noLand", extra.noLand);
}

void ReadLandAnywhere(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  actor::actorMindGoal_LandAnywhere_Extra_s& extra = settings.landAnywhere;
  ReadFlyAround(fields, extra._common);
  fields.Read("timeOutTimer", extra.timeOutTimer);
  fields.Read("runOnlyIfLastGoalFailed", extra.runOnlyIfLastGoalFailed);
  fields.Read("canLandOnReluctantSurface", extra.canLandOnReluctantSurface);
}

void ReadGoToStateUsingButtons(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  fields.Read("transitionDb", settings.goToStateUsingButtons.transitionDb);
}

void ReadClimbAround(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  actor::actorMindGoal_ClimbAround_Extra_s& extra = settings.climbAround;
  fields.Read("direction", extra.direction);
  fields.Read("postEscapeDirection", extra.postEscapeDirection);
  fields.Read("desiredNode", extra.desiredNode);
  fields.Read("stopMinTime", extra.stopMinTime);
  fields.Read("stopMaxTime", extra.stopMaxTime);
}

void ReadGenerateRandomDestination(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  actor::actorMindGoal_GenerateRandomDestination_Extra_s& extra = settings.generateRandomDestination;
  fields.Read("distMin", extra.distMin);
  fields.Read("distMax", extra.distMax);
  fields.Read("relativeToSetupPosition", extra.relativeToSetupPosition);
}

void ReadWalkToDestination(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  ReadWalkTo(fields, settings.walkToDestination.walkTo);
  fields.Read("dontRunIfLastGoalFailed", settings.walkToDestination.dontRunIfLastGoalFailed);
}

void ReadWaitForFlag(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  fields.Read("flag", settings.waitForFlag.flag);
  fields.Read("value", settings.waitForFlag.value);
}

void ReadWalkToDestinationSurfaceAware(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  actor::actorMindGoal_WalkToDestinationSurfaceAware_Extra_s& extra = settings.walkToDestinationSurfaceAware;
  fields.Read("reluctantSurfaceScript", extra.reluctantSurfaceScript);
  fields.Read("preferredSurfaceScript", extra.preferredSurfaceScript);
  fields.Read("openGateScript", extra.openGateScript);
  fields.Read("isPlayerDirected", extra.isPlayerDirected);
  fields.Read("initWalkToCommonUsingSoftwareDefaults", extra.initWalkToCommonUsingSoftwareDefaults);
  fields.Read("failIfDestinationOccupied", extra.failIfDestinationOccupied);
  fields.Read("ignoreActorOccupancy", extra.ignoreActorOccupancy);
  ReadWalkTo(fields, extra.walkTo);
}

void ReadClearGoalsIfExitStatus(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  fields.Read("exitStatus", settings.clearGoalsIfExitStatus.exitStatus);
}

void ReadGetWalking(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  fields.Read("allowTiptoe", settings.getWalking.allowTiptoe);
  fields.Read("getWalkingQuick", settings.getWalking.getWalkingQuick);
}

void ReadSimulateButtonPressWithAbort(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  fields.Read("buttons", settings.simulateButtonPressWithAbort.buttons);
}

void ReadWait(records::Json& fields, actorMindScriptGoalSettings_u& settings) {
  fields.Read("timeMin", settings.wait.timeMin);
  fields.Read("timeMax", settings.wait.timeMax);
}

// A goal type a script may hold: its name, its id, the bytes of its settings (its extra structure's) and their reader.
struct GoalType {
  std::string_view name;
  uint32_t id;
  uint32_t settingsBytes;
  void (*read)(records::Json& fields, actorMindScriptGoalSettings_u& settings);
};
constexpr GoalType kGoalTypes[] = {
    {"ClearGoalsIfExitStatus", actor::actorMindGoalId_ClearGoalsIfExitStatus, sizeof(actor::actorMindGoal_ClearGoalsIfExitStatus_Extra_s), ReadClearGoalsIfExitStatus},
    {"ClimbAround", actor::actorMindGoalId_ClimbAround, sizeof(actor::actorMindGoal_ClimbAround_Extra_s), ReadClimbAround},
    {"GenerateRandomDestination", actor::actorMindGoalId_GenerateRandomDestination, sizeof(actor::actorMindGoal_GenerateRandomDestination_Extra_s), ReadGenerateRandomDestination},
    {"GetFlying", actor::actorMindGoalId_GetFlying, sizeof(actor::actorMindGoal_TakeOff_Extra_s), ReadTakeOff},
    {"GetStanding", actor::actorMindGoalId_GetStanding, 0, ReadNothing},
    {"GetStandingQuick", actor::actorMindGoalId_GetStandingQuick, 0, ReadNothing},
    {"GetWalking", actor::actorMindGoalId_GetWalking, sizeof(actor::actorMindGoal_GetWalking_Extra_s), ReadGetWalking},
    {"GoToStateUsingButtons", actor::actorMindGoalId_GoToStateUsingButtons, sizeof(actor::actorMindGoal_GoToStateUsingButtons_Extra_s), ReadGoToStateUsingButtons},
    {"LandAnywhere", actor::actorMindGoalId_LandAnywhere, sizeof(actor::actorMindGoal_LandAnywhere_Extra_s), ReadLandAnywhere},
    {"LandAtTarget", actor::actorMindGoalId_LandAtTarget, sizeof(actor::actorMindGoal_LandAtTarget_Extra_s), ReadLandAtTarget},
    {"LandImmediately", actor::actorMindGoalId_LandImmediately, 0, ReadNothing},
    {"MeanderWait", actor::actorMindGoalId_MeanderWait, 0, ReadNothing},
    {"PopDestinationPosition", actor::actorMindGoalId_PopDestinationPosition, 0, ReadNothing},
    {"SimulateButtonPressWithAbort", actor::actorMindGoalId_SimulateButtonPressWithAbort, sizeof(actor::actorMindGoal_SimulateButtonPressWithAbort_Extra_s), ReadSimulateButtonPressWithAbort},
    {"TakeOff", actor::actorMindGoalId_TakeOff, sizeof(actor::actorMindGoal_TakeOff_Extra_s), ReadTakeOff},
    {"Wait", actor::actorMindGoalId_Wait, sizeof(actor::actorMindGoal_SetNoAttackTimer_Extra_s), ReadWait},
    {"WaitForFlag", actor::actorMindGoalId_WaitForFlag, sizeof(actor::actorMindGoal_WaitForFlag_Extra_s), ReadWaitForFlag},
    {"WalkToDestination", actor::actorMindGoalId_WalkToDestination, sizeof(actor::actorMindGoal_WalkToDestination_Extra_s), ReadWalkToDestination},
    {"WalkToDestinationSurfaceAware", actor::actorMindGoalId_WalkToDestinationSurfaceAware, sizeof(actor::actorMindGoal_WalkToDestinationSurfaceAware_Extra_s), ReadWalkToDestinationSurfaceAware},
};

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  actor::actorMindScriptAsset_s asset;
  const nlohmann::json* goals = fields.List(document, "goals");
  for (size_t i = 0; goals != nullptr && i < goals->size(); ++i) {
    fields.Begin((*goals)[i], std::format("goal {}", i));
    const std::string name = fields.Text("goal");
    const GoalType* type = nullptr;
    for (const GoalType& candidate : kGoalTypes) {
      if (candidate.name == name) type = &candidate;
    }
    if (type == nullptr) {
      if (!name.empty()) {
        fields.Refuse(std::format("goal {}: \"{}\" is not a goal type a mind script holds", i, name));
      }
      continue;
    }
    actorMindScriptGoal_s& goal = asset.goals.emplace_back();
    std::memset(&goal, 0, sizeof(goal));
    goal.id = type->id;
    goal.settingsBytes = type->settingsBytes;
    type->read(fields, goal.settings);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(asset)) + records::BytesOf(asset.goals);
  return fields.Give(std::move(asset), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderActorgoals;
const Loader kLoaderActorgoals{
    .type = "actorgoals",
    .load = Load,
};

}  // namespace detip::native::assets

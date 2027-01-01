// actor_mind_goal_id, native: goal ids by name, and the save of a goal type's sizes.

#include <cstdint>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_pending.h"
#include "game/actor/actor_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The goal names (0x82BF6BCC), sorted: actorMindGoalId_e 1 to 97 in order.
constexpr const char* kGoalNames[] = {
    "actorMindGoalId_AvatarCamAttachedToCentreOfActors",
    "actorMindGoalId_AvatarCamAttachedToFocalActor",
    "actorMindGoalId_AvatarCamAttachedToHead",
    "actorMindGoalId_AvatarCamBouncerBoardCam",
    "actorMindGoalId_AvatarCamBoundedCam",
    "actorMindGoalId_AvatarCamCouchSocial",
    "actorMindGoalId_AvatarCamFight",
    "actorMindGoalId_AvatarCamFrameAvatar",
    "actorMindGoalId_AvatarCamSpinningAroundFocalActor",
    "actorMindGoalId_AvatarCamStaticPosition",
    "actorMindGoalId_AvatarCamTotemCam",
    "actorMindGoalId_BeginScript",
    "actorMindGoalId_CalloutExec",
    "actorMindGoalId_CameraShot",
    "actorMindGoalId_Celebrate",
    "actorMindGoalId_CelebrateIfFlag",
    "actorMindGoalId_ClearGoals",
    "actorMindGoalId_ClearGoalsIfExitStatus",
    "actorMindGoalId_ClearGoalsIfFarFromTarget",
    "actorMindGoalId_ClimbAround",
    "actorMindGoalId_Evade",
    "actorMindGoalId_EvadeFly",
    "actorMindGoalId_FlyAround",
    "actorMindGoalId_FlyToDestination",
    "actorMindGoalId_FlyToDestinationWithLand",
    "actorMindGoalId_FlyToPoint",
    "actorMindGoalId_FlyToPointWithDirection",
    "actorMindGoalId_FlyToTarget",
    "actorMindGoalId_FollowFocalActor",
    "actorMindGoalId_GenerateEvasionDestination",
    "actorMindGoalId_GenerateLandTarget",
    "actorMindGoalId_GenerateRandomDestination",
    "actorMindGoalId_GenerateRandomDestinationInFront",
    "actorMindGoalId_GetFlying",
    "actorMindGoalId_GetStanding",
    "actorMindGoalId_GetStandingQuick",
    "actorMindGoalId_GetWalking",
    "actorMindGoalId_GoToStateUsingButtons",
    "actorMindGoalId_Interactive",
    "actorMindGoalId_JumpToDestinationPosition",
    "actorMindGoalId_JumpToPath",
    "actorMindGoalId_JumpToPoint",
    "actorMindGoalId_LandAnywhere",
    "actorMindGoalId_LandAtPoint",
    "actorMindGoalId_LandAtTarget",
    "actorMindGoalId_LandImmediately",
    "actorMindGoalId_MeanderToDestination",
    "actorMindGoalId_MeanderWait",
    "actorMindGoalId_MonkeyPlayerButtonMash",
    "actorMindGoalId_MonkeyPlayerButtonPress",
    "actorMindGoalId_MonkeyPlayerMoveToDestination",
    "actorMindGoalId_MonkeyPlayerMoveToTarget",
    "actorMindGoalId_MonkeyPlayerSetDestination",
    "actorMindGoalId_MonkeyPlayerSetRandomDestination",
    "actorMindGoalId_MonkeyPlayerSetRandomTarget",
    "actorMindGoalId_MonkeyPlayerWait",
    "actorMindGoalId_ObserveTarget",
    "actorMindGoalId_PopDestinationPosition",
    "actorMindGoalId_ReformAtPosition",
    "actorMindGoalId_ReturnToSetupPosition",
    "actorMindGoalId_ScaleActor",
    "actorMindGoalId_SetActorPadSticks",
    "actorMindGoalId_SetAttackState",
    "actorMindGoalId_SetBodyFlag",
    "actorMindGoalId_SetDestinationToPoint",
    "actorMindGoalId_SetGoalFlag",
    "actorMindGoalId_SetHitsEnabled",
    "actorMindGoalId_SetNoAttackTimer",
    "actorMindGoalId_SetPath",
    "actorMindGoalId_SetState",
    "actorMindGoalId_SetStateIfAnimIsAtEnd",
    "actorMindGoalId_SetStateIfFlag",
    "actorMindGoalId_SetStateIfFlagRnd",
    "actorMindGoalId_ShuffleToDestination",
    "actorMindGoalId_SimulateButtonPress",
    "actorMindGoalId_SimulateButtonPressWithAbort",
    "actorMindGoalId_StandIdle",
    "actorMindGoalId_StepInDirection",
    "actorMindGoalId_TakeOff",
    "actorMindGoalId_TraverseClimbPole",
    "actorMindGoalId_TurnToFaceAvatar",
    "actorMindGoalId_TurnToFaceDestination",
    "actorMindGoalId_TurnToFacePoint",
    "actorMindGoalId_TurnToFaceTarget",
    "actorMindGoalId_Wait",
    "actorMindGoalId_WaitForFlag",
    "actorMindGoalId_WaitForPath",
    "actorMindGoalId_WaitForPinataBodyFlag",
    "actorMindGoalId_WaitUntilCanAttack",
    "actorMindGoalId_WaitUntilInputEnabled",
    "actorMindGoalId_WalkToDestination",
    "actorMindGoalId_WalkToDestinationIgnoreObstructions",
    "actorMindGoalId_WalkToDestinationSurfaceAware",
    "actorMindGoalId_WalkToPoint",
    "actorMindGoalId_WalkToTarget",
    "actorMindGoalId_WalkToTargetAvatar",
    "actorMindGoalId_Worried",
};

constexpr int32_t kLastGoalName = static_cast<int32_t>(sizeof(kGoalNames) / sizeof(kGoalNames[0])) - 1;

static_assert(kLastGoalName == 96 && kLastGoalName + 2 == static_cast<int32_t>(kGoalIdCount));

}  // namespace

// actorMindGoalIdGetFromName(name): the goal's id (its index in the sorted names, plus one); 0 (the null goal) for an
// empty or unknown name.
uint32_t actorMindGoalIdGetFromName(const char* name) {
  if (name[0] == 0) {
    return 0;
  }
  const int32_t index = FindSortedName(kGoalNames, kLastGoalName, name, gl::glStringCompare);
  return index == -1 ? 0 : static_cast<uint32_t>(index + 1);
}
DETIP_NATIVE(sub_821A7C50, actorMindGoalIdGetFromName);

// actorMindGoalIdGetName(id), native only: the goal's name without its "actorMindGoalId_" prefix (WalkToDestination
// for its id), for the debug views; null for the null goal or an id past the names.
const char* actorMindGoalIdGetName(uint32_t id) {
  constexpr size_t kPrefix = sizeof("actorMindGoalId_") - 1;
  if (id == 0 || id > static_cast<uint32_t>(kLastGoalName) + 1) {
    return nullptr;
  }
  return kGoalNames[id - 1] + kPrefix;
}

// actorMindGoalData_Serialise(stream, data): a goal type's sizes (8 bytes): structSize, runtimeStructSize. These are
// the guest's byte counts as the guest's goal data table has them.
int32_t actorMindGoalData_Serialise(serialise::serialiseStream_s* stream, actorMindGoalData_s* data) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorMindGoalData_s)));
  RWInt(stream, &data->structSize, "structSize");
  RWInt(stream, &data->runtimeStructSize, "runtimeStructSize");
  return 1;
}
DETIP_NATIVE(sub_821A7CE0, actorMindGoalData_Serialise);

}  // namespace detip::native::actor

// support_actor_mind_goal, native: goals the support code adds to an actor's mind: turn to face the destination, set a
// body flag, clear the goals on an exit status, and set the actor's pad sticks.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/support/support_core.h"

namespace detip::native::support {

namespace {

constexpr float kTurnToFaceTolerance = 5.0f;  // 0x820E6E90
constexpr int32_t kExitStatusAny = 5;

// The body flag the flag goal sets (actorBodyFlagId_e names at 0x82BF6FD0, +180).
constexpr const char* kFlagIsReactingToShovelHit = "actorBodyFlagId_IsReactingToShovelHit";
constexpr size_t kFlagNameSize = 48;

// A goal's own type.
template <typename Goal>
Goal* GoalAs(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

// strncpy_s(dst, size, string, size - 1): the name copied, cut to fit and terminated.
void CopyName(char* dst, size_t size, const char* string) {
  const size_t length = strnlen(string, size - 1);
  std::memcpy(dst, string, length);
  dst[length] = '\0';
}

}  // namespace

// supportActorMindGoalAdd_TurnToFaceDestination(mind): goal 82 (with a tolerance of 5) then goal 35 added after the
// mind's current goal; the first of the two.
actor::actorMindGoal_s* supportActorMindGoalAdd_TurnToFaceDestination(actor::actorMindInst_s* mind) {
  actor::actorMindGoal_s* goal = actor::actorMindGoalAdd(mind, actor::actorMindGoalId_TurnToFaceDestination);
  actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
  GoalAs<actor::actorMindGoal_TurnToFaceDestination_s>(goal)->extra.tolerance = kTurnToFaceTolerance;
  return goal;
}
DETIP_NATIVE(sub_82285E30, supportActorMindGoalAdd_TurnToFaceDestination);

// supportActorMindGoalAdd_WaitForFlagX(mind, unused, set): goal 64 (SetBodyFlag in the goal table) at the head of the
// goals, on the body flag actorBodyFlagId_IsReactingToShovelHit, set or cleared by `set`; the goal.
actor::actorMindGoal_s* supportActorMindGoalAdd_WaitForFlagX(actor::actorMindInst_s* mind, uint32_t unused, uint32_t set) {
  static_cast<void>(unused);
  actor::actorMindGoal_s* goal = actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_SetBodyFlag);
  auto* flag = GoalAs<actor::actorMindGoal_SetBodyFlag_s>(goal);
  CopyName(flag->extra.flag, kFlagNameSize, kFlagIsReactingToShovelHit);
  flag->extra.set = set;
  return goal;
}
DETIP_NATIVE(sub_82285ED0, supportActorMindGoalAdd_WaitForFlagX);

// supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind): goal 18 after the mind's current goal, for any exit status (5).
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind) {
  actor::actorMindGoal_s* goal = actor::actorMindGoalAdd(mind, actor::actorMindGoalId_ClearGoalsIfExitStatus);
  GoalAs<actor::actorMindGoal_ClearGoalsIfExitStatus_s>(goal)->extra.exitStatus = kExitStatusAny;
  return goal;
}
DETIP_NATIVE(sub_82285F30, supportActorMindGoalAdd_ClearGoalsIfExitStatus);

// supportActorMindGoalAdd_SetActorPadSticksX(mind, mainStick, subStick): goal 62 at the head of the goals, with each
// stick that is given (a flag, then its x and y).
actor::actorMindGoal_s* supportActorMindGoalAdd_SetActorPadSticksX(actor::actorMindInst_s* mind, const float* mainStick, const float* subStick) {
  actor::actorMindGoal_s* goal = actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_SetActorPadSticks);
  auto& sticks = GoalAs<actor::actorMindGoal_SetActorPadSticks_s>(goal)->extra;
  sticks.stickMainSet = mainStick != nullptr ? 1u : 0u;
  if (sticks.stickMainSet != 0) {
    sticks.stickMain.x = mainStick[0];
    sticks.stickMain.y = mainStick[1];
  }
  sticks.stickSubSet = subStick != nullptr ? 1u : 0u;
  if (sticks.stickSubSet != 0) {
    sticks.stickSub.x = subStick[0];
    sticks.stickSub.y = subStick[1];
  }
  return goal;
}
DETIP_NATIVE(sub_82285F90, supportActorMindGoalAdd_SetActorPadSticksX);

}  // namespace detip::native::support

// actor_mind_achievegoal, native: what the actor mind class does each tick for the goals that act at once (setting a
// state, a body flag, a scale, pad input, a goal flag) or wait on something (an anim's end, a body flag, a time), and
// what it tells the goal list next.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/actor/actor_body.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_pending.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The messages the goals send the actor: its scale changed (89), and a goal flag set (72), whose handler answers at +4
// whether the goal list is to be cleared.
constexpr uint32_t kMsgScaled = 89;
constexpr uint32_t kMsgGoalFlagSet = 72;

struct GoalFlagSetMsg {
  obj::objMsg_s msg;
  uint32_t clearGoalList;  // the actor's answer
  uint32_t flag;           // actorGoalFlag_e
};

// The net sync dirty flag that has the actor's matrix rebuilt.
constexpr uint32_t kDirtyRebuildMatrix = 0x100;

// actorBodyFlagId_IsStanding: waited on, it counts as reached at once while either of two pinata body flag bytes (the
// guest's +0x415 and +0x444 of the body) is set.
constexpr uint32_t kFlagIsStanding = 50;
constexpr uint32_t kPinataFlagHeldA = 5;  // +0x415
constexpr uint32_t kPinataFlagHeldB = pinataactor::kFlagUseOldFloor;  // +0x444

// The goal flag names after actorGoalFlag_Null (0x82BF6D54), sorted: actorGoalFlag_e 1 to 3.
constexpr const char* kGoalFlagNames[] = {
    "actorGoalFlag_AttackDone",
    "actorGoalFlag_AttackPrepareDone",
    "actorGoalFlag_CantFindWeapon",
};
constexpr int32_t kGoalFlagLast = 2;

// A goal as the goal type it is.
template <typename Goal>
Goal* As(actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

// Whether a body flag is set (one bit of the body's flag bytes).
uint32_t BodyFlagIsSet(actorBodyInst_s* body, uint32_t flag) {
  return (BodyFlags(body)[flag >> 3] & (1u << (flag & 7))) != 0 ? 1u : 0u;
}

// mlRndInstFloat on the calling thread's seed: nonzero with the chance given.
uint32_t RandomChance(float chance) {
  return ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance);
}

// The body's state set to the one named, when the name is one. Returns Achieved.
uint32_t SetStateByName(actorBodyInst_s* body, const char* name) {
  const uint32_t state = actorBodyStateIdGetIdFromName(name);
  if (state != 0) {
    actorBodyStateSetState(body, state);
  }
  return kGoalStatusAchieved;
}

// ScaleActor: the actor scaled evenly to the goal's factor of its z scale (its matrix to be rebuilt when that changes
// it), the matrix built and the actor told (message 89).
uint32_t ScaleActor(actorMindGoal_ScaleActor_s* goal, avatar::avatarInst_s* actor) {
  ml::mlVec* scale = avatar::avatarInstGetScale(actor);
  const float scaleZ = scale->z;
  const float factor = goal->extra.scalar * scaleZ;
  if (!(scale->x == factor && scale->y == factor && scaleZ == factor)) {
    uint32_t* dirty = avatar::avatarInstGetNetSyncDirtyFlags(actor);
    const uint32_t flags = *dirty;
    *scale = {factor, factor, factor};
    *avatar::avatarInstGetMtxIsValid(actor) = 0;
    *dirty = flags | kDirtyRebuildMatrix;
  }
  avatar::avatarMtxBuild(actor);
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgScaled);
  SendMsg(actor, &msg);
  return kGoalStatusAchieved;
}

// SetActorPadSticks: the pad's current frame given the goal's main stick when it is set, and its sub stick when that
// is.
uint32_t SetActorPadSticks(actorMindGoal_SetActorPadSticks_s* goal, avatar::avatarInst_s* actor) {
  pad::padInfo_s* pad = ActorOf(actor)->_vpad.pad;
  if (goal->extra.stickMainSet != 0) {
    float* sticks = pad::padInfoGetCurrentFrameSticks(pad);
    sticks[0] = goal->extra.stickMain.x;
    sticks[1] = goal->extra.stickMain.y;
  }
  if (goal->extra.stickSubSet == 0) {
    return kGoalStatusAchieved;
  }
  float* sticks = pad::padInfoGetCurrentFrameSticks(pad);
  sticks[2] = goal->extra.stickSub.x;
  sticks[3] = goal->extra.stickSub.y;
  return kGoalStatusAchieved;
}

// SetBodyFlag: the named body flag set when the goal says so, else cleared.
uint32_t SetBodyFlag(actorMindGoal_SetBodyFlag_s* goal, actorBodyInst_s* body) {
  const bool set = goal->extra.set != 0;
  const uint32_t flag = actorBodyFlagGetFlagIdFromName(goal->extra.flag);
  uint8_t& bits = BodyFlags(body)[flag >> 3];
  const uint8_t bit = static_cast<uint8_t>(1u << (flag & 7));
  bits = set ? static_cast<uint8_t>(bits | bit) : static_cast<uint8_t>(bits & ~bit);
  return kGoalStatusAchieved;
}

// SetGoalFlag: message 72 to the actor with the goal flag named (its index plus one, 0 for an empty or unknown name);
// ClearGoalList when the actor answers nonzero, else Achieved.
uint32_t SetGoalFlag(actorMindGoal_SetGoalFlag_s* goal, avatar::avatarInst_s* actor) {
  GoalFlagSetMsg msg;
  obj::objMsgInit(&msg.msg, kMsgGoalFlagSet);
  const char* name = goal->extra.goalFlag;
  uint32_t flag = 0;
  if (name[0] != 0) {
    const int32_t index = FindSortedName(kGoalFlagNames, kGoalFlagLast, name, gl::glStringCompare);
    flag = index == -1 ? 0u : static_cast<uint32_t>(index + 1);
  }
  msg.flag = flag;
  SendMsg(actor, &msg.msg);
  return msg.clearGoalList != 0 ? kGoalStatusClearGoalList : kGoalStatusAchieved;
}

// SetStateIfFlag and SetStateIfFlagRnd: whether the named body flag is as the goal wants.
bool FlagIsAsWanted(const char* name, int32_t wanted, actorBodyInst_s* body) {
  const uint32_t flag = actorBodyFlagGetFlagIdFromName(name);
  return wanted == static_cast<int32_t>(BodyFlagIsSet(body, flag));
}

// Wait: processing until the goal has run its time, forever when both its limits are 0.
uint32_t Wait(actorMindGoal_Wait_s* goal) {
  if (goal->extra.timeMin == 0.0f && goal->extra.timeMax == 0.0f) {
    return kGoalStatusProcessing;
  }
  return goal->_goal.time < goal->runtime.time ? kGoalStatusProcessing : kGoalStatusAchieved;
}

// WaitForFlag: achieved once the named body flag is as the goal wants (at once for IsStanding while either pinata
// holding byte is set); otherwise processing, its timeout (when its word is not 0) counted down by the actor's time
// step, and once that runs out GetStandingQuick goes first and the list restarts.
uint32_t WaitForFlag(actorMindInst_s* mind, actorMindGoal_WaitForFlag_s* goal, avatar::avatarInst_s* actor, actorBodyInst_s* body) {
  const uint32_t flag = actorBodyFlagGetFlagIdFromName(goal->extra.flag);
  const uint8_t* pinataFlags = reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags;
  if (flag == kFlagIsStanding && (pinataFlags[kPinataFlagHeldB] != 0 || pinataFlags[kPinataFlagHeldA] != 0)) {
    return kGoalStatusAchieved;
  }
  if (goal->extra.value == static_cast<int32_t>(BodyFlagIsSet(body, flag))) {
    return kGoalStatusAchieved;
  }
  if (std::bit_cast<uint32_t>(goal->runtime.timeOut) == 0) {
    return kGoalStatusProcessing;
  }
  const float left = goal->runtime.timeOut - avatar::avatarInstGetTimerSecs(actor);
  goal->runtime.timeOut = std::max(left, 0.0f);
  if (!(goal->runtime.timeOut == 0.0f)) {
    return kGoalStatusProcessing;
  }
  actorMindGoalAddToHead(mind, actorMindGoalId_GetStandingQuick);
  return kGoalStatusFailedRestart;
}

// WaitUntilInputEnabled: processing while anything keeps the body's input disabled.
uint32_t WaitUntilInputEnabled(actorBodyInst_s* body) {
  if (body->_input.ignoreThisFrame != 0 || body->_input.disableCount != 0) {
    return kGoalStatusProcessing;
  }
  return body->_input.disableTimer == 0.0f ? kGoalStatusAchieved : kGoalStatusProcessing;
}

}  // namespace

// _actorMindAchieveGoal(mind, goal): one tick of the goals the mind class carries out itself, by the goal's id; any
// other goal is achieved at once. Returns the goal's status (actorMindGoal_Status_e).
uint32_t _actorMindAchieveGoal(actorMindInst_s* mind, actorMindGoal_s* goal) {
  avatar::avatarInst_s* actor = mind->actor;
  actorBodyInst_s* body = ActorOf(actor)->body;
  switch (goal->id) {
    case actorMindGoalId_BeginScript:
      actorMindScriptBegin(mind, As<actorMindGoal_BeginScript_s>(goal)->extra.scriptLabel);
      return kGoalStatusAchievedAbort;
    case actorMindGoalId_CalloutExec: {
      const int32_t callout = avatar::avatarCalloutIdGetId(As<actorMindGoal_CalloutExec_s>(goal)->extra.calloutId);
      avatar::avatarCalloutExec(avatar::avatarInstGetCallouts(actor), callout, nullptr, nullptr, actor, actor);
      return kGoalStatusAchieved;
    }
    case actorMindGoalId_ClearGoals:
      return RandomChance(As<actorMindGoal_ClearGoals_s>(goal)->extra.probOfClearing) != 0 ? kGoalStatusClearGoalList : kGoalStatusAchieved;
    case actorMindGoalId_ClearGoalsIfExitStatus:
      if (static_cast<int32_t>(mind->_goal.lastExitStatus) != As<actorMindGoal_ClearGoalsIfExitStatus_s>(goal)->extra.exitStatus) {
        return kGoalStatusAchieved;
      }
      return kGoalStatusClearGoalList;
    case actorMindGoalId_ClearGoalsIfFarFromTarget:
      return kGoalStatusClearGoalList;
    case actorMindGoalId_PopDestinationPosition: {
      const int32_t index = mind->destinationPositionIndex;
      if (index > 0) {
        mind->destinationPositionIndex = index - 1;
      }
      return kGoalStatusAchieved;
    }
    case actorMindGoalId_ScaleActor:
      return ScaleActor(As<actorMindGoal_ScaleActor_s>(goal), actor);
    case actorMindGoalId_SetActorPadSticks:
      return SetActorPadSticks(As<actorMindGoal_SetActorPadSticks_s>(goal), actor);
    case actorMindGoalId_SetBodyFlag:
      return SetBodyFlag(As<actorMindGoal_SetBodyFlag_s>(goal), body);
    case actorMindGoalId_SetGoalFlag:
      return SetGoalFlag(As<actorMindGoal_SetGoalFlag_s>(goal), actor);
    case actorMindGoalId_SetState:
      return SetStateByName(body, As<actorMindGoal_SetState_s>(goal)->extra.stateId);
    case actorMindGoalId_SetStateIfAnimIsAtEnd: {
      actorMindGoal_SetStateIfAnimIsAtEnd_s* atEnd = As<actorMindGoal_SetStateIfAnimIsAtEnd_s>(goal);
      if (avatar::avatarAnimIsStreamAtEnd(actor, static_cast<uint32_t>(atEnd->extra.streamId)) == 0) {
        return kGoalStatusProcessing;
      }
      return SetStateByName(body, atEnd->extra.stateId);
    }
    case actorMindGoalId_SetStateIfFlag: {
      actorMindGoal_SetStateIfFlag_s* ifFlag = As<actorMindGoal_SetStateIfFlag_s>(goal);
      if (FlagIsAsWanted(ifFlag->extra.flag, ifFlag->extra.value, body)) {
        return SetStateByName(body, ifFlag->extra.stateId);
      }
      return ifFlag->extra.wait != 0 ? kGoalStatusProcessing : kGoalStatusAchieved;
    }
    case actorMindGoalId_SetStateIfFlagRnd: {
      actorMindGoal_SetStateIfFlagRnd_s* ifFlag = As<actorMindGoal_SetStateIfFlagRnd_s>(goal);
      if (!FlagIsAsWanted(ifFlag->extra.flag, ifFlag->extra.value, body)) {
        return ifFlag->extra.wait != 0 ? kGoalStatusProcessing : kGoalStatusAchieved;
      }
      if (RandomChance(ifFlag->extra.probability) == 0) {
        return kGoalStatusAchieved;
      }
      return SetStateByName(body, ifFlag->extra.stateId);
    }
    case actorMindGoalId_SimulateButtonPress:
      pad::padInfoSetButtonsManual(ActorOf(actor)->_vpad.pad, static_cast<uint32_t>(As<actorMindGoal_SimulateButtonPress_s>(goal)->extra.buttons));
      return kGoalStatusAchieved;
    case actorMindGoalId_SimulateButtonPressWithAbort:
      pad::padInfoSetButtonsManual(ActorOf(actor)->_vpad.pad, static_cast<uint32_t>(As<actorMindGoal_SimulateButtonPressWithAbort_s>(goal)->extra.buttons));
      return kGoalStatusAchievedAbort;
    case actorMindGoalId_Wait:
      return Wait(As<actorMindGoal_Wait_s>(goal));
    case actorMindGoalId_WaitForFlag:
      return WaitForFlag(mind, As<actorMindGoal_WaitForFlag_s>(goal), actor, body);
    case actorMindGoalId_WaitUntilInputEnabled:
      return WaitUntilInputEnabled(body);
    default:
      return kGoalStatusAchieved;
  }
}
DETIP_NATIVE(sub_821A7450, _actorMindAchieveGoal);

}  // namespace detip::native::actor

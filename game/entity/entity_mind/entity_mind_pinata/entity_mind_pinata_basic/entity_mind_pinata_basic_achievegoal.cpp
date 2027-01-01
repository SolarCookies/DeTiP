// entity_mind_pinata_basic_achievegoal, native: a basic pinata mind's goals: climbing, getting flying or standing,
// landing, going to a state, waiting for a body flag, taking off, and the path goals (setting a path, waiting for a
// branch of it, and jumping onto its node). Every other goal is the actor mind's.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal.h"

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_body.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_climb.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_getflying.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_getstanding.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_landimmediately.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_takeoff.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

// actorMindGoalId_e (retail): the goals handled here run from 20 for 69 ids.
constexpr uint32_t kGoalIdFirst = 20;
constexpr uint32_t kGoalIdCount = 69;

// The go to state message (484): its answers, and the transition that pops the state.
constexpr uint32_t kMsgGoToState = kMsgStateTransition;
constexpr int32_t kAnswerDone = 125;
constexpr int32_t kAnswerFailed = 126;
constexpr int32_t kTransitionPopState = 75;
constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kTransitionStandQuick = 99;

// The pinata body flags the goals read (their byte from the flags at +1040).
constexpr uint32_t kFlagOnPath = 5;
constexpr uint32_t kFlagPathSpacing = 11;  // waits for its spot on the path to clear
constexpr uint32_t kFlagClimbing = 52;

constexpr uint32_t kHitMaskActors = 4;
constexpr int32_t kClassPinataActor = 5;

constexpr float kMinPathScale = 0.01f;  // 820E62A4

// The stats of an actor (its juice's stats unit, guest +0xAD0 of the actor), null without.
const stats::statsCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  const stats::statsManagerUnit_s* unit = pinataactor::PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// entityBodyPinataPathResetMovement, inlined: no next, previous or avoided node and no avoided or front avatar.
void ResetMovement(entityBodyPinataInst_s* body) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = -1;
  movement.prevNodeIdx[0] = -1;
  movement.prevNodeIdx[1] = -1;
  for (int32_t& node : movement.avoidNodeIdx) {
    node = -1;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
}

// avatarTimerCountDown on a goal's timer, inlined: a running timer (its word tested, so -0 counts) stepped down, never
// below zero. True only when it runs out now; a timer already at zero keeps the goal waiting.
bool TimerRunsOut(float* timer, const avatar::avatarInst_s* actor) {
  uint32_t bits;
  std::memcpy(&bits, timer, sizeof(bits));
  if (bits == 0) {
    return false;
  }
  const float left = *timer - actor->_timer.secs;
  const float clamped = std::max(left, 0.0f);
  *timer = clamped;
  return clamped == 0.0f;
}

// The go to state using buttons goal: the transition named by the goal's extra sent to the body's state machine
// (message 484) and the pad's buttons set from its answer: done (2) or failed (5) by the answer, the pop state
// transition aborts as achieved (3), anything else runs (1).
uint32_t GoToState(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  auto* goToState = basic::GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(goal);
  const uint32_t transition = support::supportPinataActorStateGetTransitionFromDb(goToState->extra.transitionDb);
  avatar::avatarInst_s* actor = mind->actor;
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  pad::padInfo_s* vpad = actor::ActorOf(actor)->_vpad.pad;
  entityMsgStateTransition_s message;
  obj::objMsgInit(&message.msg, kMsgGoToState);
  message.transition = transition;
  message.value = 0;
  actor::actorStateInst_s* handler = body->_state.controller;
  if (handler != nullptr) {
    actor::SendMsg(actor::AsObj(handler), &message.msg);
  }
  pad::padInfoSetButtonsManual(vpad, static_cast<uint32_t>(message.value));
  const int32_t answer = static_cast<int32_t>(message.transition);
  if (answer == kAnswerDone) {
    return basic::kStatusAchieved;
  }
  if (answer == kAnswerFailed) {
    return basic::kStatusFailed;
  }
  return static_cast<int32_t>(transition) == kTransitionPopState ? basic::kStatusAchievedAbort : basic::kStatusProcessing;
}

// The set path goal: a host's pinata leaves every path but its first (left unoccupied, its movement reset when the path
// changes or when it was the last one, a climbing pinata's trigger avatar told it got off), then takes the goal's path
// (a handle) at the goal's node, reusing the top entry when it is free; on the same path the next node is cleared, else
// the movement is reset (2). Without a path 5.
uint32_t SetPath(actor::actorMindGoal_s* goal, avatar::avatarInst_s* actor) {
  auto* setPath = basic::GoalAs<actor::actorMindGoal_SetPath_s>(goal);
  ds::dsHandleUnit_s* handle = setPath->extra.handle;
  auto* path = handle != nullptr ? static_cast<avatar::avatarInst_s*>(handle->object.get()) : nullptr;
  entityBodyPinataInst_s* body = EntityPinataBodyOf(actor::ActorOf(actor)->body.get());
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  body->_pathMovement.personalSpaceRadius = setPath->extra.personalSpaceRadius;
  if (path == nullptr) {
    return basic::kStatusFailed;
  }
  ds::dsList2_s* paths = &body->pathList;
  for (;;) {
    avatar::avatarInst_s* owner = actorBody->actor;
    if (!avatar::IsLocal(owner)) {
      break;
    }
    entityBodyPinataPath_s* top = basic::PathTop(body);
    auto* first = reinterpret_cast<entityBodyPinataPath_s*>(paths->base.get());
    if (top->isOccupied != 0) {
      entityBodyPinataPathSetOccupied(owner, body, 0u);
    }
    if (top != first) {
      ds::dsList2RemoveBlockQuick(paths, top);
    } else {
      ResetMovement(body);
      if (BodyFlag(body, kFlagClimbing) != 0) {
        BodyFlag(body, kFlagClimbing) = 0;
        // The actor's trigger avatar (pinataactorInst_s +0xE60) is enabled again.
        scene::scenePinataTriggerAvatar_s* notify = pinataactor::PinataActorOf(owner)->triggerActivator;
        if (notify != nullptr) {
          notify->enabled = 1;
        }
      }
    }
    entityBodyPinataPath_s* newTop = nullptr;
    if (paths->top != paths->base) {
      newTop = reinterpret_cast<entityBodyPinataPath_s*>(paths->top.get() - paths->blockSize);
      if (newTop != nullptr && top->pathAvatar != newTop->pathAvatar) {
        ResetMovement(body);
      }
    }
    if (newTop == first) {
      break;
    }
  }

  const int32_t node = setPath->extra.nodeIndex;
  if (!avatar::IsLocal(actorBody->actor)) {
    return basic::kStatusAchieved;
  }
  body->_pathMovement.pathScale = 1.0f;
  entityBodyPinataPath_s* top = basic::PathTop(body);
  entityBodyPinataPath_s* entry = top;
  if (top == nullptr || top->isOccupied != 0) {
    entry = static_cast<entityBodyPinataPath_s*>(ds::dsList2Insert(paths));
  }
  entry->pathAvatar = path;
  entry->currentNodeIdx = node;
  entry->isOccupied = 0;
  entry->perchIdx = -1;
  if (top != nullptr && top->pathAvatar == path) {
    body->_pathMovement.nextNodeIdx = -1;
    return basic::kStatusAchieved;
  }
  ResetMovement(body);
  return basic::kStatusAchieved;
}

// The wait for path goal: the branch of the path's current node must be free and available in the goal's direction,
// and its node available to the pinata (5 when not, once the goal's timer runs out; 1 meanwhile). A pinata with body
// flag 11 also waits for its spot to clear of other path pinatas. Then the branch takes the wanted direction (2).
uint32_t WaitForPath(actor::actorMindGoal_s* goal, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  auto* wait = basic::GoalAs<actor::actorMindGoal_WaitForPath_s>(goal);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  entityBodyPinataPath_s* top = basic::PathTop(body);
  entityBodyPinataPathMovement_s* movement = &body->_pathMovement;
  if (top == nullptr || top->pathAvatar == nullptr || top->currentNodeIdx == -1) {
    return basic::kStatusFailed;
  }
  movement->wantedDirection = wait->extra.direction;
  if (top->isOccupied != 0) {
    return basic::kStatusAchieved;
  }
  const int32_t node = top->currentNodeIdx;
  avatar::avatarInst_s* path = top->pathAvatar;
  avatar::avatarVertexPathBranch_s* branch = nullptr;
  if (node != -1) {
    branch = path->_vertexPath.branch.get() + path->_vertexPath.vertexPath->vertexNodeList[node].pathId;
  }
  if (branch->isDisabled != 0) {
    return basic::kStatusFailed;
  }
  const bool available = avatar::avatarVertexPathBranchIsAvailable(branch, wait->extra.direction) != 0 && support::supportPinataActorPathIsNodeAvailable(actor, node, top, movement, 1u) != 0;
  if (!available) {
    return TimerRunsOut(&wait->runtime.timeOut, actor) ? basic::kStatusFailed : basic::kStatusProcessing;
  }
  if (BodyFlag(body, kFlagPathSpacing) != 0) {
    // Another pinata on a path, standing (flag 5 clear) without flag 11, in the way blocks it.
    const float radius = actorBody->actor->scale.z * actorBody->radius;
    bool blocked = false;
    ml::mlVec position;
    avatar::avatarPosGet(actor, &position);
    scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(actor->scene));
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hit->ignoreList)) = actor;
    avatar::avatarInst_s* pathAvatar = top->pathAvatar;
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hit->ignoreList)) = pathAvatar;
    const int32_t count = scene::sceneObjHitTestStaticSphereVol(hit, &position, radius, kHitMaskActors);
    for (int32_t i = 0; i < count; ++i) {
      avatar::avatarInst_s* other = hit->contacts[i].avatar;
      if (obj::objInstIsDerivedFrom(&other->objectInstance, kClassPinataActor) == 0) {
        continue;
      }
      const entityBodyPinataInst_s* otherBody = EntityPinataBodyOf(actor::ActorOf(other)->body.get());
      if (BodyFlag(otherBody, kFlagOnPath) != 0 || other->_hit.hitMask == 0) {
        continue;
      }
      if (BodyFlag(otherBody, kFlagPathSpacing) == 0) {
        blocked = true;
        break;
      }
    }
    scene::sceneObjHitUnlock(hit);
    if (blocked && !TimerRunsOut(&wait->runtime.timeOut, actor)) {
      return basic::kStatusProcessing;
    }
  }
  branch->currentDirection = movement->wantedDirection;
  return basic::kStatusAchieved;
}

// The jump to path goal: the pinata warped onto its path's current node, turned towards the node's first connected
// node (through the path avatar's matrix) and scaled by the stats' path scale (at least 0.01) times the stats'
// scale and its juice's game scale (the scale marked changed when it differs).
uint32_t JumpToPath(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  entityBodyPinataPath_s* top = basic::PathTop(body);
  entityBodyPinataPathMovement_s* movement = &body->_pathMovement;
  if (top == nullptr || top->pathAvatar == nullptr || top->currentNodeIdx == -1) {
    return basic::kStatusAchieved;
  }
  avatar::avatarInst_s* path = top->pathAvatar;
  const stats::statsCommon_s* stats = ActorStats(actor);
  const db::dbVertexPath_s* nodes = path->_vertexPath.vertexPath;
  const float jumpScale = stats::statsCommonGetScale(stats);
  const float objScale = static_cast<const pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get())->gameScale;
  const ml::mlVec* position = &avatar::avatarVertexPathGetNodePosPtr(path, top->currentNodeIdx)->position;
  const db::dbVertexPathNode_s* record = &nodes->vertexNodeList[top->currentNodeIdx];
  const ml::mlVec direction = TransformPoint(record->connectedNodePtrList[0]->pos, path->_mtx.basis) - *position;
  float angles[2];
  ml::mlVecGetPitchYaw(&direction, &angles[0], &angles[1]);
  ml::mlRot_s rotation{angles[0], angles[1], 0.0f};
  avatar::avatarRotSetPYR(actor, &rotation);
  actor::actorBodyInst_s* ownBody = actor::ActorOf(actor)->body;
  if (ownBody != nullptr) {
    actor::actorBodyRotationClearWantedRotation(ownBody);
  }
  support::supportPinataActorPosWarp(actor, position);
  const float pathScale = stats::statsCommonGetPathScale(ActorStats(actor));
  movement->pathScale = pathScale;
  movement->pathScale = std::max(kMinPathScale, pathScale);
  const float scale = (movement->pathScale * jumpScale) * objScale;
  if (actor->scale.x == scale && actor->scale.y == scale && actor->scale.z == scale) {
    return basic::kStatusAchieved;
  }
  const uint32_t flags = actor->objectInstance._netsync.actualDirtyFlags;
  actor->scale.x = scale;
  actor->scale.y = scale;
  actor->_mtx.isValid = 0;
  actor->scale.z = scale;
  actor->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  return basic::kStatusAchieved;
}

}  // namespace

// _entityMindPinataBasicAchieveGoal(mind, goal): one tick of a basic pinata mind's goal, by its id; goals not handled
// here go to _actorMindAchieveGoal.
uint32_t _entityMindPinataBasicAchieveGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  avatar::avatarInst_s* actor = mind->actor;
  const uint32_t id = goal->id;
  entityBodyPinataInst_s* body = EntityPinataBodyOf(actor::ActorOf(actor)->body.get());
  if (id - kGoalIdFirst >= kGoalIdCount) {
    return actor::_actorMindAchieveGoal(mind, goal);
  }
  switch (id) {
    case actor::actorMindGoalId_ClimbAround:
      return entityMindPinataBasicAchieveGoal_ClimbAround(mind, goal);
    case actor::actorMindGoalId_GetFlying: {
      auto* getFlying = basic::GoalAs<actor::actorMindGoal_GetFlying_s>(goal);
      return entityMindPinataBasic_meGetFlyingCommon(mind, goal, &getFlying->runtime, kFlyingFlagToScripts, kFlyingFlagToScriptCount, getFlying->extra.getFlyingQuick);
    }
    case actor::actorMindGoalId_GetStanding:
      return entityMindPinataBasic_meGetStandingCommon(mind, goal, &basic::GoalAs<actor::actorMindGoal_GetStanding_s>(goal)->runtime._common, kStandingFlagToScripts, kStandingFlagToScriptCount, kTransitionStand);
    case actor::actorMindGoalId_GetStandingQuick:
      return entityMindPinataBasic_meGetStandingCommon(mind, goal, &basic::GoalAs<actor::actorMindGoal_GetStandingQuick_s>(goal)->runtime._common, kStandQuickFlagToScripts, kStandQuickFlagToScriptCount, kTransitionStandQuick);
    case actor::actorMindGoalId_GetWalking:
      return entityMindPinataBasic_meGetStandingCommon(mind, goal, &basic::GoalAs<actor::actorMindGoal_GetWalking_s>(goal)->runtime._common, kStandingFlagToScripts, kStandingFlagToScriptCount, kTransitionStand);
    case actor::actorMindGoalId_GoToStateUsingButtons:
      return GoToState(mind, goal);
    case actor::actorMindGoalId_JumpToPath:
      return JumpToPath(actor, EntityPinataBodyOf(actor::ActorOf(actor)->body.get()));
    case actor::actorMindGoalId_LandImmediately:
      return entityMindPinataBasicAchieveGoal_LandImmediately(mind, goal);
    case actor::actorMindGoalId_SetHitsEnabled:
      return basic::kStatusAchieved;
    case actor::actorMindGoalId_SetPath:
      return SetPath(goal, actor);
    case actor::actorMindGoalId_TakeOff:
      return entityMindPinataBasicAchieveGoal_TakeOff(mind, goal);
    case actor::actorMindGoalId_WaitForPath:
      return WaitForPath(goal, actor, body);
    case actor::actorMindGoalId_WaitForPinataBodyFlag: {
      // Done once the body's flag has the wanted value; else waits out the timer and stands (6).
      auto* wait = basic::GoalAs<actor::actorMindGoal_WaitForPinataBodyFlag_s>(goal);
      if (static_cast<int32_t>(wait->extra.value) == static_cast<int32_t>(BodyFlag(body, static_cast<uint32_t>(wait->extra.flag)))) {
        return basic::kStatusAchieved;
      }
      if (!TimerRunsOut(&wait->runtime.timeOut, actor)) {
        return basic::kStatusProcessing;
      }
      actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_GetStanding);
      return basic::kStatusRestart;
    }
    default:
      return actor::_actorMindAchieveGoal(mind, goal);
  }
}
DETIP_NATIVE(sub_8239B238, _entityMindPinataBasicAchieveGoal);

}  // namespace detip::native::entity

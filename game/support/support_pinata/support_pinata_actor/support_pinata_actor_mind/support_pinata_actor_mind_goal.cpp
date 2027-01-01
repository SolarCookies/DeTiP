// support_pinata_actor_mind_goal, native: the goal adders of the pinata minds. Each puts a goal on a mind's goal list
// and fills the settings the goal's state reads: fly, land, turn, walk, wait for a path, reform and the like. Every
// adder returns the goal it added.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;
using namespace actor;

namespace {

constexpr float kWalkFracMin = std::bit_cast<float>(0x3F333333u);      // 0x8204E438, 0.7
constexpr float kWalkRadiusScale = std::bit_cast<float>(0x3F8CCCCDu);  // 0x8212E10C, 1.1

// The fly around types (actorMindGoal_FlyAround_Extra_s.type) and the fly region the adders give.
constexpr int32_t kFlyTypeFree = 0;
constexpr int32_t kFlyTypeDestination = 1;
constexpr int32_t kFlyTypePursue = 2;
constexpr int32_t kFlyTypeEvade = 3;
constexpr int32_t kFlyRegionAny = 3;

// A land at point goal's filter type, and the garden region a landing anywhere takes.
constexpr int32_t kLandAtPointFilter = 7;
constexpr int32_t kRegionAnywhere = 3;

// The script names the surface aware walk plays.
constexpr const char* kReactSurfaceReluctant = "reactsurfacereluctant";  // 0x8212F8EC
constexpr const char* kReactSurfacePreferred = "reactsurfacepreferred";  // 0x8212F8D4
constexpr const char* kOpenGate = "openGate";                            // 0x8212F630
constexpr uint32_t kSurfaceScriptSize = 48;

avatar::avatarInst_s* MindActor(actor::actorMindInst_s* mind) {
  return mind->actor;
}

// A handle field given a handle (the inlined assignment): the one it held released through the pool, the new one's
// count raised; nothing when it already holds it.
void AssignHandle(ds::dsHandleWorkspace_s* pool, Ptr<ds::dsHandleUnit_s>* field, ds::dsHandleUnit_s* handle) {
  ds::dsHandleUnit_s* current = *field;
  if (handle == current) {
    return;
  }
  if (current != nullptr) {
    ds::dsHandleCompare(pool, &current);
    *field = current;
  }
  if (handle != nullptr) {
    ++handle->refCount;
    *field = handle;
  }
}

// The pinata workspace's handle pool of an actor's scene.
ds::dsHandleWorkspace_s* PinataHandles(avatar::avatarInst_s* actor) {
  return scene::scenePinataGetHandles(app::appSceneGetPinata(actor->scene));
}

// The land anywhere goal some landings add after them: 60 seconds, run only if the landing failed, reluctant surfaces
// allowed, in the landing's region.
void AddLandAnywhere(actor::actorMindInst_s* mind, int32_t region) {
  auto* land = GoalAs<actorMindGoal_LandAnywhere_s>(actorMindGoalAdd(mind, actorMindGoalId_LandAnywhere));
  land->extra.timeOutTimer = 60.0f;
  land->extra.runOnlyIfLastGoalFailed = 1;
  land->extra.canLandOnReluctantSurface = 1;
  land->extra._common.flyRegion = region;
}

// A fly around goal with its time and types.
actorMindGoal_s* AddFlyAround(actor::actorMindInst_s* mind, float time, int32_t type, int32_t region) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_FlyAround);
  auto* fly = GoalAs<actorMindGoal_FlyAround_s>(goal);
  fly->extra._common.goalTime = time;
  fly->extra.type = type;
  fly->extra.flyRegion = region;
  return goal;
}

}  // namespace

// supportPinataActorMindGoalAdd_ReformAtPositionX(mind, pos): a reform goal at pos, 60 and 15 seconds of its timers,
// with the actor's current position as its last.
actorMindGoal_s* supportPinataActorMindGoalAdd_ReformAtPositionX(actor::actorMindInst_s* mind, const ml::mlVec* pos) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_ReformAtPosition);
  auto* reform = GoalAs<actorMindGoal_ReformAtPosition_s>(goal);
  reform->extra.targetPosition = *pos;
  reform->runtime.timeout = 60.0f;
  reform->runtime.stoppedTimer = 15.0f;
  avatar::avatarPosGet(MindActor(mind), &reform->runtime.lastPos);
  return goal;
}
DETIP_NATIVE(sub_825501B8, supportPinataActorMindGoalAdd_ReformAtPositionX);

// supportPinataActorMindGoalAdd_FlyAroundX(mind, time): fly around freely for time.
actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundX(actor::actorMindInst_s* mind, float time) {
  return AddFlyAround(mind, time, kFlyTypeFree, kFlyRegionAny);
}
DETIP_NATIVE(sub_82550260, supportPinataActorMindGoalAdd_FlyAroundX);

// supportPinataActorMindGoalAdd_FlyAroundPursueX(mind, target, time): fly around after target (the mind's target now)
// for time.
actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundPursueX(actor::actorMindInst_s* mind, avatar::avatarInst_s* target, float time) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_FlyAround);
  AnimalMind(mind)->targetAvatar = target;
  auto* fly = GoalAs<actorMindGoal_FlyAround_s>(goal);
  fly->extra._common.goalTime = time;
  fly->extra.type = kFlyTypePursue;
  fly->extra.flyRegion = kFlyRegionAny;
  return goal;
}
DETIP_NATIVE(sub_825502D8, supportPinataActorMindGoalAdd_FlyAroundPursueX);

// supportPinataActorMindGoalAdd_FlyAroundEvadeX(mind, target, time): fly around away from target (the mind's target
// now) for time.
actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundEvadeX(actor::actorMindInst_s* mind, avatar::avatarInst_s* target, float time) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_FlyAround);
  AnimalMind(mind)->targetAvatar = target;
  auto* fly = GoalAs<actorMindGoal_FlyAround_s>(goal);
  fly->extra._common.goalTime = time;
  fly->extra.type = kFlyTypeEvade;
  fly->extra.flyRegion = kFlyRegionAny;
  return goal;
}
DETIP_NATIVE(sub_82550360, supportPinataActorMindGoalAdd_FlyAroundEvadeX);

// supportPinataActorMindGoalAdd_FlyToDestinationX(mind, time): fly to the mind's destination, for at most time, in
// region 0.
actorMindGoal_s* supportPinataActorMindGoalAdd_FlyToDestinationX(actor::actorMindInst_s* mind, float time) {
  return AddFlyAround(mind, time, kFlyTypeDestination, 0);
}
DETIP_NATIVE(sub_825503E0, supportPinataActorMindGoalAdd_FlyToDestinationX);

// supportPinataActorMindGoalAdd_LandAtTargetX(mind, mode, target, hover, region, minTime, maxTime, approach): land on
// the target whose handle target holds, timing out after a random time between minTime and maxTime; with hover a
// land anywhere goal follows. (The original takes mode in r4, target in r7, hover in r9 and region in r10; the other
// words it never reads are left out.)
actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtTargetX(actor::actorMindInst_s* mind, int32_t mode, const Ptr<ds::dsHandleUnit_s>* target, uint32_t hover, int32_t region, float minTime, float maxTime, float approach) {
  ds::dsHandleWorkspace_s* pool = PinataHandles(MindActor(mind));
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_LandAtTarget);
  auto* land = GoalAs<actorMindGoal_LandAtTarget_s>(goal);
  land->extra.filterType = mode;
  land->extra.timeOutTimer = RandomRange(minTime, maxTime);
  AssignHandle(pool, &land->extra.handle, *target);
  land->extra.cosAngleTolerance = approach;
  land->extra._common.flyRegion = region;
  if (hover != 0) {
    AddLandAnywhere(mind, region);
  }
  return goal;
}
DETIP_NATIVE(sub_82550458, supportPinataActorMindGoalAdd_LandAtTargetX);

// supportPinataActorMindGoalAdd_LandAtPointX(mind, pos, hover, minTime, maxTime): land at pos (none: at the
// destination, anywhere) timing out after a random time between minTime and maxTime; with hover a land anywhere goal
// follows. (The original takes hover in r8; the words between it never reads.)
actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtPointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t hover, float minTime, float maxTime) {
  int32_t region = kRegionAnywhere;
  avatar::avatarInst_s* actor = MindActor(mind);
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_LandAtPoint);
  auto* land = GoalAs<actorMindGoal_LandAtPoint_s>(goal);
  if (pos != nullptr) {
    land->extra.pos = *pos;
    region = garden::gardenRegionGetRegionIdFromPosition(PinataActor(actor)->juice.garden, pos);
  }
  land->extra._landAtTarget.filterType = kLandAtPointFilter;
  const float time = RandomRange(minTime, maxTime);
  land->extra._landAtTarget.cosAngleTolerance = -1.0f;
  land->extra.useDestinationPtr = pos == nullptr ? 1u : 0u;
  land->extra._landAtTarget._common.flyRegion = region;
  land->extra._landAtTarget.timeOutTimer = time;
  if (hover != 0) {
    AddLandAnywhere(mind, region);
  }
  return goal;
}
DETIP_NATIVE(sub_825505C0, supportPinataActorMindGoalAdd_LandAtPointX);

// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, atHead): turn to face pos within 5 seconds, then pop the
// state; at the head of the goal list (before everything else) or at its end.
actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t atHead) {
  actorMindGoal_s* goal = nullptr;
  if (atHead != 0) {
    SetTransition(actorMindGoalAddToHead(mind, actorMindGoalId_GoToStateUsingButtons), kTransitionPopState);
    goal = actorMindGoalAddToHead(mind, actorMindGoalId_TurnToFacePoint);
  } else {
    goal = actorMindGoalAdd(mind, actorMindGoalId_TurnToFacePoint);
    AddTransitionGoal(mind, kTransitionPopState);
  }
  auto* turn = GoalAs<actorMindGoal_TurnToFacePoint_s>(goal);
  turn->extra.tolerance = 5.0f;
  turn->extra.targetPosition = *pos;
  return goal;
}
DETIP_NATIVE(sub_82550720, supportPinataActorMindGoalAdd_TurnToFacePointX);

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, time): turn to face avatar (the mind's target now)
// trying for time, within 5 seconds, followed by a get standing goal.
actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_TurnToFaceAvatar);
  AnimalMind(mind)->targetAvatar = avatar;
  auto* turn = GoalAs<actorMindGoal_TurnToFaceAvatar_s>(goal);
  turn->extra.tryTimer = time;
  turn->extra.tolerance = 5.0f;
  actorMindGoalAdd(mind, actorMindGoalId_GetStanding);
  return goal;
}
DETIP_NATIVE(sub_825507D8, supportPinataActorMindGoalAdd_TurnToFaceAvatarX);

// supportPinataActorMindGoalAdd_WalkToDestinationX(mind, speed): walk to the mind's destination with the default walk
// settings at speed (0: the body's own).
actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationX(actor::actorMindInst_s* mind, float speed) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_WalkToDestination);
  meInitDefault_WalkToCommon(mind, &GoalAs<actorMindGoal_WalkToDestination_s>(goal)->extra.walkTo, speed);
  return goal;
}
DETIP_NATIVE(sub_82550878, supportPinataActorMindGoalAdd_WalkToDestinationX);

// supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(mind, isPlayerDirected, atHead, speed): walk to the
// destination reacting to surfaces (the reactsurfacereluctant, reactsurfacepreferred and openGate scripts), at the
// head of the goal list or at its end. (The original takes isPlayerDirected in r7 and atHead in r8; the words between
// it never reads.)
actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(actor::actorMindInst_s* mind, uint32_t isPlayerDirected, uint32_t atHead, float speed) {
  actorMindGoal_s* goal = atHead != 0 ? actorMindGoalAddToHead(mind, actorMindGoalId_WalkToDestinationSurfaceAware) : actorMindGoalAdd(mind, actorMindGoalId_WalkToDestinationSurfaceAware);
  auto* walk = GoalAs<actorMindGoal_WalkToDestinationSurfaceAware_s>(goal);
  CopyName(walk->extra.reluctantSurfaceScript, kSurfaceScriptSize, kReactSurfaceReluctant);
  CopyName(walk->extra.preferredSurfaceScript, kSurfaceScriptSize, kReactSurfacePreferred);
  CopyName(walk->extra.openGateScript, kSurfaceScriptSize, kOpenGate);
  walk->extra.isPlayerDirected = isPlayerDirected;
  meInitDefault_WalkToCommon(mind, &walk->extra.walkTo, speed);
  return goal;
}
DETIP_NATIVE(sub_825508F8, supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX);

// supportPinataActorMindGoalAdd_WaitForPathX(mind, direction, time): wait up to time for a path in direction.
actorMindGoal_s* supportPinataActorMindGoalAdd_WaitForPathX(actor::actorMindInst_s* mind, int32_t direction, float time) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_WaitForPath);
  auto* wait = GoalAs<actorMindGoal_WaitForPath_s>(goal);
  wait->extra.time = time;
  wait->extra.direction = direction;
  return goal;
}
DETIP_NATIVE(sub_825509A0, supportPinataActorMindGoalAdd_WaitForPathX);

// supportPinataActorMindGoalAdd_GetWalkingX(mind, quick): get walking, quickly or not, without tiptoeing.
actorMindGoal_s* supportPinataActorMindGoalAdd_GetWalkingX(actor::actorMindInst_s* mind, uint32_t quick) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_GetWalking);
  auto* walking = GoalAs<actorMindGoal_GetWalking_s>(goal);
  walking->extra.getWalkingQuick = quick;
  walking->extra.allowTiptoe = 0;
  return goal;
}
DETIP_NATIVE(sub_82550A18, supportPinataActorMindGoalAdd_GetWalkingX);

// supportPinataActorMindGoalAdd_SetPathTarget(mind, target): a set path goal for the path target whose handle target
// holds: its owner's handle, its node and the actor's path speed. Retail quirk: an actor without a stats unit reads the
// speed from guest address 1304; natively the accessor is handed the null stats.
actorMindGoal_s* supportPinataActorMindGoalAdd_SetPathTarget(actor::actorMindInst_s* mind, const Ptr<ds::dsHandleUnit_s>* target) {
  avatar::avatarInst_s* actor = MindActor(mind);
  ds::dsHandleWorkspace_s* pool = app::appSceneGetHandles(actor->scene);
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_SetPath);
  auto* setPath = GoalAs<actorMindGoal_SetPath_s>(goal);
  avatar::avatarInst_s* owner = nullptr;
  int32_t node = 0;
  const ds::dsHandleUnit_s* handle = *target;
  if (handle != nullptr) {
    const auto* entry = static_cast<const scene::scenePinataTargetUnion_s*>(handle->object.get());
    owner = entry->target.owner;
    node = entry->nodeIndex;
  }
  setPath->extra.handle = nullptr;
  if (owner != nullptr) {
    AssignHandle(pool, &setPath->extra.handle, owner->_handle);
  }
  setPath->extra.nodeIndex = node;
  setPath->extra.personalSpaceRadius = stats::statsActorGetPathSpeed(OwnStats(actor));
  return goal;
}
DETIP_NATIVE(sub_82550A88, supportPinataActorMindGoalAdd_SetPathTarget);

// supportPinataActorMindGoalAdd_GenerateLandTarget(mind, region, target, atHead, radius): a goal that picks a landing
// spot on the target whose handle target holds, at the head of the goal list or at its end. (The original takes a word
// in r4 it never reads.)
actorMindGoal_s* supportPinataActorMindGoalAdd_GenerateLandTarget(actor::actorMindInst_s* mind, int32_t region, const Ptr<ds::dsHandleUnit_s>* target, uint32_t atHead, float radius) {
  ds::dsHandleWorkspace_s* pool = PinataHandles(MindActor(mind));
  actorMindGoal_s* goal = atHead != 0 ? actorMindGoalAddToHead(mind, actorMindGoalId_GenerateLandTarget) : actorMindGoalAdd(mind, actorMindGoalId_GenerateLandTarget);
  auto* generate = GoalAs<actorMindGoal_GenerateLandTarget_s>(goal);
  generate->extra.cosAngleTolerance = radius;
  generate->extra.filterType = region;
  generate->extra.maxHeight = 0.0f;
  AssignHandle(pool, &generate->extra.handle, *target);
  return goal;
}
DETIP_NATIVE(sub_82550B88, supportPinataActorMindGoalAdd_GenerateLandTarget);

// supportPinataActorMindGoalAdd_SetHitsEnabledX(mind, enabled): turn the body's hits on or off.
actorMindGoal_s* supportPinataActorMindGoalAdd_SetHitsEnabledX(actor::actorMindInst_s* mind, uint32_t enabled) {
  actorMindGoal_s* goal = actorMindGoalAdd(mind, actorMindGoalId_SetHitsEnabled);
  GoalAs<actorMindGoal_SetHitsEnabled_s>(goal)->extra.enableHits = enabled;
  return goal;
}
DETIP_NATIVE(sub_82550C40, supportPinataActorMindGoalAdd_SetHitsEnabledX);

// meInitDefault_WalkToCommon(mind, walk, speed): the walk settings most walk goals start from: a top speed fraction of
// 0.7 to 1, no distance threshold, speed (0: the body's urgency) and the distance before slowing down from the body's
// smallest turning radius (times 1.1 plus 2, by the actor's scale, at least 2), times 5 plus 10, at most 50 (fsel
// picks: a NaN takes the other side).
void meInitDefault_WalkToCommon(actor::actorMindInst_s* mind, actor::actorMindGoal_WalkTo_Common_s* walk, float speed) {
  entity::entityBodyPinataInst_s* body = PinataBody(ActorOf(MindActor(mind))->body.get());
  walk->rndFracTopSpeed.min = kWalkFracMin;
  walk->rndFracTopSpeed.max = 1.0f;
  if (speed == 0.0f) {
    speed = body->urgency;
  }
  walk->distThreshold = 0.0f;
  const avatar::avatarInst_s* owner = body->pinataBody.actorBody.actor;
  const float size = body->_turningCircle.smallestRadius * kWalkRadiusScale + 2.0f;
  const float scaled = size * owner->scale.z;
  walk->urgency = speed;
  const float atLeast = std::max(2.0f, scaled);
  const float radius = atLeast * 5.0f + 10.0f;
  walk->distBeforeDecel = std::min(radius, 50.0f);
}
DETIP_NATIVE(sub_82550CA8, meInitDefault_WalkToCommon);

}  // namespace detip::native::support

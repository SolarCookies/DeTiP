// entity mind pinata animal initialisegoal, native (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_animal/entity_mind_pinata_animal_initialisegoal.cpp): the animal mind's goal initialisation.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_initialisegoal.h"

#include <bit>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/scene/scene_pinata_target.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::entity {

namespace {

using namespace actor;

// pinataactorBody flags the goals test (a byte each from +0x410).
constexpr uint32_t kFlagFlying = 18;         // +0x422
constexpr uint32_t kFlagAirborne = 22;       // +0x426
constexpr uint32_t kFlagNoTiptoe = 94;       // +0x46E: the body never tiptoes on reluctant surfaces

// The actor body's flag bits the turn to face avatar goal tests (byte 7 of its flag bits: flags 56 and 57).
constexpr uint32_t kFlagBitsByteTurn = 7;

// actorMindGoal_FlyAroundType_e: a fly around that lands.
constexpr int32_t kFlyAroundTypeLand = 4;

// actorMindGoal_Status_e values the start returns.
constexpr uint32_t kStatusProcessing = kGoalStatusProcessing;
constexpr uint32_t kStatusAchieved = kGoalStatusAchieved;
constexpr uint32_t kStatusFailed = 5;
constexpr uint32_t kStatusProcessingRestart = 7;

// The goal ids of the switch's table (21 on, 75 of them).
constexpr uint32_t kGoalIdFirst = actorMindGoalId_Evade;
constexpr uint32_t kGoalIdTableSize = 75;

// The state transitions the turning goals go through first: into the turn state, whose tick reads the stick the goal
// points, and back to standing first when the body still turns.
constexpr char kTransitionTurn[] = "supportPinataActorStateTransition_Turn";    // 0x820D98C8
constexpr char kTransitionStand[] = "supportPinataActorStateTransition_Stand";  // 0x820D9148

constexpr float kFlyTimer = std::bit_cast<float>(0x3A83126Fu);          // 0.001 (0x8204A4A0)
constexpr float kLandMaxStick = std::bit_cast<float>(0x3F333333u);      // 0.7 (0x8204E438)
constexpr float kLandCircleScale = 3.0f;                                // 0x8212B3DC
constexpr float kAnyRadius = -1.0f;                                     // 0x820F5ABC: the land target's radius

// mlRndInstFloatRange on the global seed, inlined: a random float from min to max.
float RandomRange(float min, float max) {
  return min + (max - min) * AnimalRandomUnit();
}

// entityBodyPinataSetUrgency, inlined: the body's urgency, when the goal gives one above zero.
uint32_t SetUrgency(entityBodyPinataInst_s* body, float urgency) {
  if (urgency > 0.0f) {
    body->urgency = urgency;
  }
  return kStatusAchieved;
}

// supportPinataActorMindGoalAdd_GoToStateX, inlined: a go to state goal at the head for the transition.
void AddGoToState(actorMindInst_s* mind, const char* transition) {
  auto* const goal = reinterpret_cast<actorMindGoal_GoToStateUsingButtons_s*>(actorMindGoalAddToHead(mind, actorMindGoalId_GoToStateUsingButtons));
  libcmt::strncpy_s(goal->extra.transitionDb, sizeof(goal->extra.transitionDb), transition, sizeof(goal->extra.transitionDb) - 1);
}

// meInit_FlyAround, inlined: the fly around runtime from its extra (goal time, type and fly region), with the actor's
// fly radius.
void InitFlyAround(avatar::avatarInst_s* actor, actorMindGoal_FlyAround_Runtime_s* runtime, const actorMindGoal_FlyAround_Extra_s* extra) {
  runtime->_common.goalTimeRemaining = extra->_common.goalTime;
  runtime->_common.stuckTimer = 0.0f;
  runtime->_common.initialised = 0;
  runtime->_common.collisionAvoidance = 0;
  runtime->_common.timer = kFlyTimer;
  runtime->_common.maxStickY = 1.0f;
  runtime->_common.radius = support::supportPinataActorStateMovementGetFlyRadius(actor);
  runtime->type = extra->type;
  runtime->takeOff = 1;
  runtime->flyRegion = extra->flyRegion;
  runtime->_birdProofFenceContactMonitor.windowOfOpportunityTimer = 0.0f;
  runtime->_birdProofFenceContactMonitor.immunityTimer = 0.0f;
  runtime->_birdProofFenceContactMonitor.recentContactsCount = 0;
}

// supportPinataActorMindGoalAdd_GetFlyingX, inlined: a get flying goal at the head unless the body is flying (flag
// 18): 7 when it was added, else 2.
uint32_t GetFlyingUnlessFlying(actorMindInst_s* mind, const entityBodyPinataInst_s* body) {
  if (PinataBodyFlag(body, kFlagFlying) != 0) {
    return kStatusAchieved;
  }
  reinterpret_cast<actorMindGoal_GetFlying_s*>(actorMindGoalAddToHead(mind, actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
  return kStatusProcessingRestart;
}

// The facing goals: the direction from the animal at position to the target in the XZ plane, normalised (the Z axis
// when it has no length), stored as its Z then its X.
void StoreFacing(ml::mlVec* direction, const ml::mlVec* position, float targetX, float targetZ, ml::mlV2_s* out) {
  const ml::mlVec axisZ{0.0f, 0.0f, 1.0f};  // mlVecConstAxisZ (0x820EB790)
  *direction = {targetX - position->x, 0.0f, targetZ - position->z};
  ml::mlVecNormalizeOr(direction, direction, &axisZ);
  *out = {direction->z, direction->x};
}

// meInit_LandAtTarget(mind, body, runtime, extra): a land at target goal starts once the body is airborne (flag 22;
// else 5, failed): a fly around of type 4 (land) set up from the extra (meInit_FlyAround, inlined, with the actor's fly
// radius), its time out from the extra, a generate land target goal added for the extra's target group and filter with
// the stats' fly around maximum height (0 without stats, what the original reads from low guest memory), and a get
// flying goal (34, at the head) unless flag 18 is set. 7 (the goals run).
uint32_t meInit_LandAtTarget(actorMindInst_s* mind, const entityBodyPinataInst_s* body, actorMindGoal_LandAtTarget_Runtime_s* runtime, actorMindGoal_LandAtTarget_Extra_s* extra) {
  if (PinataBodyFlag(body, kFlagAirborne) == 0) {
    return kStatusFailed;
  }
  actorMindGoal_Fly_Runtime_Common_s& fly = runtime->_common._common;
  const float goalTime = extra->_common._common.goalTime;
  extra->_common.type = kFlyAroundTypeLand;
  fly.initialised = 0;
  fly.goalTimeRemaining = goalTime;
  fly.collisionAvoidance = 0;
  fly.timer = kFlyTimer;
  fly.maxStickY = 1.0f;
  fly.stuckTimer = 0.0f;
  fly.radius = support::supportPinataActorStateMovementGetFlyRadius(mind->actor);
  runtime->_common.type = extra->_common.type;
  runtime->_common.takeOff = 1;
  runtime->_common._birdProofFenceContactMonitor.windowOfOpportunityTimer = 0.0f;
  runtime->_common.flyRegion = extra->_common.flyRegion;
  runtime->_common._birdProofFenceContactMonitor.immunityTimer = 0.0f;
  fly.goalTimeRemaining = 0.0f;
  runtime->_common._birdProofFenceContactMonitor.recentContactsCount = 0;
  runtime->timeOutTimer = extra->timeOutTimer;
  const scene::scenePinataTargetHandle_s group = extra->handle;
  actorMindGoal_GenerateLandTarget_s* const landTarget = reinterpret_cast<actorMindGoal_GenerateLandTarget_s*>(support::supportPinataActorMindGoalAdd_GenerateLandTarget(mind, extra->filterType, &group, 1, kAnyRadius));
  const stats::statsActorAnimal_s* const stats = ActorStats(mind->actor);
  landTarget->extra.maxHeight = stats != nullptr ? stats->actorCommon.movement.db.fly.flyAround.maxHeight : 0.0f;
  if (PinataBodyFlag(body, kFlagFlying) == 0) {
    reinterpret_cast<actorMindGoal_GetFlying_s*>(actorMindGoalAddToHead(mind, actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
  }
  return kStatusProcessingRestart;
}
DETIP_NATIVE(sub_82396128, meInit_LandAtTarget);

// The landing goals' start: the body's personal target group copied into the goal's target group handle (through the
// handle local), then the land at target goal set up; its result is the goal's. The handle local is set to the group
// again for the land circle that follows.
uint32_t InitLandAtTargetInGroup(actorMindInst_s* mind, const entityBodyPinataInst_s* body, actorMindGoal_LandAtTarget_Extra_s* extra, actorMindGoal_LandAtTarget_Runtime_s* runtime, scene::scenePinataTargetWorkspace_s* targets, scene::scenePinataTargetHandle_s* handle, ds::dsHandleUnit_s* personalGroup) {
  *handle = personalGroup;
  scene::scenePinataTargetGroupHandleCopy(targets, handle, &extra->handle);
  const uint32_t status = meInit_LandAtTarget(mind, body, runtime, extra);
  *handle = personalGroup;
  return status;
}

// The landing goals' land circle: three times the goal's fly radius at position in the personal target group, its
// handle kept in the goal's runtime, and the group handle copied into the goal again.
void CreateLandCircle(actorMindGoal_LandAtTarget_Extra_s* extra, actorMindGoal_LandAtPoint_Runtime_s* runtime, const ml::mlVec* position, scene::scenePinataTargetWorkspace_s* targets, scene::scenePinataTargetHandle_s* handle, ds::dsHandleUnit_s* personalGroup) {
  const float radius = runtime->_landAtTarget._common._common.radius * kLandCircleScale;
  scene::scenePinataTargetHandle_s circle;
  const scene::scenePinataTargetHandle_s* const created = scene::scenePinataTargetCreateLandCircle(&circle, targets, handle, radius, position);
  runtime->pointHandle = *created;
  *handle = personalGroup;
  scene::scenePinataTargetGroupHandleCopy(targets, handle, &extra->handle);
}

}  // namespace

// _entityMindPinataAnimalInitialiseGoal(mind, goal): the animal mind's start of a goal, after the basic pinata mind's
// (whose answer it returns unless that is 1, processing). The stuck tracking is reset, then by goal id: fly goals set
// up their fly around runtime (and add a get flying goal while the body is grounded), landing goals their target
// circle and land at target runtime, meander goals their random wait or path, turning goals their facing (after the
// turn transition, with a stand one before it while the body still turns, flag 56 or 57), and walk goals the body's
// urgency. Other goals stay processing (1).
uint32_t _entityMindPinataAnimalInitialiseGoal(actorMindInst_s* mind, actorMindGoal_s* goal) {
  entityMindPinataAnimalInst_s* const animal = EntityAnimalMindOf(mind);
  avatar::avatarInst_s* const actor = mind->actor;
  entityBodyPinataInst_s* const body = EntityPinataBodyOf(ActorPart(actor)->body.get());
  const uint32_t basic = _entityMindPinataBasicInitialiseGoal(mind, goal);
  if (static_cast<int32_t>(basic) != static_cast<int32_t>(kStatusProcessing)) {
    return basic;
  }
  // entityMindPinataAnimalStuckReset, inlined.
  entityMindPinataAnimalStuckInst_s& stuck = animal->_stuck;
  stuck.mode = 0;
  stuck.waitingForAvatar = nullptr;
  stuck.failTimer = 0.0f;
  stuck.persistentContacts.top = stuck.persistentContacts.base;
  stuck.persistentContacts.listSize = 0;
  const uint32_t id = goal->id;
  if (id - kGoalIdFirst >= kGoalIdTableSize) {
    return kStatusProcessing;
  }
  ml::mlVec* const destination = &mind->destinationPositionStack[mind->destinationPositionIndex];
  scene::scenePinataTargetHandle_s groupHandle;
  ml::mlVec direction;
  switch (id) {
    case actorMindGoalId_Evade:
    case actorMindGoalId_SetDestinationToPoint:
    case actorMindGoalId_TurnToFaceTarget:
      return kStatusAchieved;

    case actorMindGoalId_FlyAround: {
      auto* const flyAround = reinterpret_cast<actorMindGoal_FlyAround_s*>(goal);
      InitFlyAround(actor, &flyAround->runtime, &flyAround->extra);
      return GetFlyingUnlessFlying(mind, body);
    }

    case actorMindGoalId_FlyToDestination: {
      // A land at target on a circle at the destination, its handle in the runtime.
      auto* const fly = reinterpret_cast<actorMindGoal_FlyToDestination_s*>(goal);
      ds::dsHandleUnit_s* const personalGroup = body->personalTargetGroup;
      scene::scenePinataTargetWorkspace_s* const targets = &PinataGame(actor->scene)->targets;
      actorMindGoal_LandAtTarget_Extra_s* const extra = &fly->extra._landAtTarget;
      const uint32_t status = InitLandAtTargetInGroup(mind, body, extra, &fly->runtime._landAtTarget, targets, &groupHandle, personalGroup);
      extra->_common.type = 1;
      extra->noLand = 1;
      CreateLandCircle(extra, &fly->runtime, destination, targets, &groupHandle, personalGroup);
      return status;
    }

    case actorMindGoalId_FlyToPoint: {
      // Its fraction of top speed drawn between the extra's limits, and the body's urgency from it.
      auto* const fly = reinterpret_cast<actorMindGoal_FlyToPoint_s*>(goal);
      const float min = fly->extra.flyTo.rndFracTopSpeed.min;
      const float max = fly->extra.flyTo.rndFracTopSpeed.max;
      const float unit = AnimalRandomUnit();
      fly->runtime.flyTo.takeOff = 0;
      fly->runtime.flyTo.fracTopSpeed = min + (max - min) * unit;
      body->urgency = fly->extra.flyTo.urgency;
      return kStatusAchieved;
    }

    case actorMindGoalId_LandAnywhere: {
      auto* const land = reinterpret_cast<actorMindGoal_LandAnywhere_s*>(goal);
      actorMindGoal_LandAnywhere_Runtime_s* const runtime = &land->runtime;
      runtime->_common._common.maxStickY = kLandMaxStick;
      const uint32_t onlyAfterFailure = land->extra.runOnlyIfLastGoalFailed;
      runtime->wasPreparedToCrossReluctant = animal->willCrossReluctantSurfaces;
      if (onlyAfterFailure != 0 && static_cast<int32_t>(mind->_goal.lastExitStatus) != static_cast<int32_t>(kStatusFailed)) {
        return kStatusFailed;
      }
      if (PinataBodyFlag(body, kFlagAirborne) == 0) {
        return kStatusFailed;
      }
      InitFlyAround(actor, &runtime->_common, &land->extra._common);
      runtime->_common.type = kFlyAroundTypeLand;
      runtime->_common._common.goalTimeRemaining = 0.0f;
      runtime->timeOutTimer = land->extra.timeOutTimer;
      const uint32_t wasWilling = runtime->wasPreparedToCrossReluctant;
      runtime->wasBirdProofFenceInTheWay = 0;
      if (wasWilling == 0 && land->extra.canLandOnReluctantSurface != 0) {
        entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animal, 1);
      }
      return GetFlyingUnlessFlying(mind, body);
    }

    case actorMindGoalId_LandAtPoint: {
      // A land at target on a circle at the goal's point (the destination when it asks), its handle in the runtime.
      auto* const land = reinterpret_cast<actorMindGoal_LandAtPoint_s*>(goal);
      scene::scenePinataTargetWorkspace_s* const targets = &PinataGame(actor->scene)->targets;
      ds::dsHandleUnit_s* const personalGroup = body->personalTargetGroup;
      if (land->extra.useDestinationPtr != 0) {
        land->extra.pos = *destination;
      }
      actorMindGoal_LandAtTarget_Extra_s* const extra = &land->extra._landAtTarget;
      const uint32_t status = InitLandAtTargetInGroup(mind, body, extra, &land->runtime._landAtTarget, targets, &groupHandle, personalGroup);
      CreateLandCircle(extra, &land->runtime, &land->extra.pos, targets, &groupHandle, personalGroup);
      return status;
    }

    case actorMindGoalId_LandAtTarget: {
      auto* const land = reinterpret_cast<actorMindGoal_LandAtTarget_s*>(goal);
      return meInit_LandAtTarget(mind, body, &land->runtime, &land->extra);
    }

    case actorMindGoalId_MeanderToDestination: {
      auto* const meander = reinterpret_cast<actorMindGoal_MeanderToDestination_s*>(goal);
      const float urgency = meander->extra.urgency;
      meander->runtime.path = nullptr;  // runtime.idealPath
      body->urgency = urgency;
      return kStatusAchieved;
    }

    case actorMindGoalId_MeanderWait: {
      // The wait drawn between the stats' meander wait limits (0 without stats, what the original reads from low guest
      // memory).
      auto* const wait = reinterpret_cast<actorMindGoal_MeanderWait_s*>(goal);
      const stats::statsActorAnimal_s* const stats = JuiceStats(JuiceOf(actor));
      const float min = stats != nullptr ? stats->actorCommon.movement.db.meander.waitDuration.min : 0.0f;
      const float max = stats != nullptr ? stats->actorCommon.movement.db.meander.waitDuration.max : 0.0f;
      wait->runtime.waitDuration = RandomRange(min, max);
      return kStatusAchieved;
    }

    case actorMindGoalId_StepInDirection: {
      // The step's yaw: the animal's yaw plus the extra's angle and a random spread either side, in degrees.
      auto* const step = reinterpret_cast<actorMindGoal_StepInDirection_s*>(goal);
      ml::mlRot_s rotation;
      avatar::avatarRotGetPYR(actor, &rotation);
      const float unit = AnimalRandomUnit();
      const float spread = step->extra.variance;
      const float negSpread = -spread;
      const float yaw = rotation.y;
      const float angle = step->extra.yaw + (spread - negSpread) * unit + negSpread;
      step->runtime.yawAbsoluteR = yaw + angle * ml::kDegreesToRadians;
      return kStatusAchieved;
    }

    case actorMindGoalId_TurnToFaceAvatar: {
      if (PinataBodyFlag(body, kFlagAirborne) != 0) {
        return kStatusFailed;
      }
      AddGoToState(mind, kTransitionTurn);
      const uint32_t flags = ActorPart(actor)->body->_flag.bitArray.base[kFlagBitsByteTurn];
      if ((flags & 2u) != 0 || (flags & 1u) != 0) {
        AddGoToState(mind, kTransitionStand);
      }
      return kStatusProcessingRestart;
    }

    case actorMindGoalId_TurnToFaceDestination: {
      if (PinataBodyFlag(body, kFlagAirborne) != 0) {
        return kStatusFailed;
      }
      auto* const turn = reinterpret_cast<actorMindGoal_TurnToFaceDestination_s*>(goal);
      avatar::avatarPosGet(actor, &direction);
      AddGoToState(mind, kTransitionTurn);
      const ml::mlVec* const target = &mind->destinationPositionStack[mind->destinationPositionIndex];
      StoreFacing(&direction, &direction, target->x, target->z, &turn->runtime.direction);
      return kStatusProcessingRestart;
    }

    case actorMindGoalId_TurnToFacePoint: {
      if (PinataBodyFlag(body, kFlagAirborne) != 0) {
        return kStatusFailed;
      }
      auto* const turn = reinterpret_cast<actorMindGoal_TurnToFacePoint_s*>(goal);
      avatar::avatarPosGet(actor, &direction);
      AddGoToState(mind, kTransitionTurn);
      StoreFacing(&direction, &direction, turn->extra.targetPosition.x, turn->extra.targetPosition.z, &turn->runtime.direction);
      return kStatusProcessingRestart;
    }

    case actorMindGoalId_WalkToDestination: {
      auto* const walk = reinterpret_cast<actorMindGoal_WalkToDestination_s*>(goal);
      if (walk->extra.dontRunIfLastGoalFailed != 0 && static_cast<int32_t>(mind->_goal.lastExitStatus) == static_cast<int32_t>(kStatusFailed)) {
        return kStatusFailed;
      }
      walk->runtime.walkTo.fracTopSpeed = 1.0f;
      return SetUrgency(body, walk->extra.walkTo.urgency);
    }

    case actorMindGoalId_WalkToDestinationIgnoreObstructions: {
      auto* const walk = reinterpret_cast<actorMindGoal_WalkToDestinationIgnoreObstructions_s*>(goal);
      walk->runtime.walkTo.fracTopSpeed = 1.0f;
      return SetUrgency(body, walk->extra._walkToDest.walkTo.urgency);
    }

    case actorMindGoalId_WalkToDestinationSurfaceAware: {
      // Tiptoe on reluctant surfaces when the stats say so and flag 94 is clear (no stats read as zero, what the
      // original reads from low guest memory).
      auto* const walk = reinterpret_cast<actorMindGoal_WalkToDestinationSurfaceAware_s*>(goal);
      uint32_t tiptoe = 0;
      if (PinataBodyFlag(body, kFlagNoTiptoe) == 0) {
        const stats::statsActorAnimal_s* const stats = ActorStats(actor);
        if (stats != nullptr && stats->actorCommon.movement.db.surfacePreferences.tiptoeOnReluctantSurfaces != 0) {
          tiptoe = 1;
        }
      }
      walk->runtime.tiptoeOnReluctantSurfaces = tiptoe;
      walk->runtime.walkTo.fracTopSpeed = 1.0f;
      return SetUrgency(body, walk->extra.walkTo.urgency);
    }

    case actorMindGoalId_WalkToPoint: {
      auto* const walk = reinterpret_cast<actorMindGoal_WalkToPoint_s*>(goal);
      walk->runtime.walkTo.fracTopSpeed = 1.0f;
      return SetUrgency(body, walk->extra.walkTo.urgency);
    }

    case actorMindGoalId_WalkToTarget: {
      auto* const walk = reinterpret_cast<actorMindGoal_WalkToTarget_s*>(goal);
      walk->runtime.walkTo.fracTopSpeed = 1.0f;
      return SetUrgency(body, walk->extra.walkTo.urgency);
    }

    default:
      return kStatusProcessing;
  }
}
DETIP_NATIVE(sub_82395788, _entityMindPinataAnimalInitialiseGoal);

}  // namespace detip::native::entity

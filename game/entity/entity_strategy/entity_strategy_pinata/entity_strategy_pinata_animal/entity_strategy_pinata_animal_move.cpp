// entity_strategy_pinata_animal_move, native: how a pinata animal strategy moves its animal. A move starts from a move
// context (entityStrategyPinataAnimalMoveContext_s, copied into the strategy's move state), picks walking or flying for
// the destination and adds the mind goals that get the animal there (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_move.cpp).
//
// Stage 1 names the move state's words by what this file does with them; the native fields keep the names the move's
// serialiser saves them under (entityStrategyPinataAnimalMove_s): originalTargetCategory is the kind of move started
// (0 to a position, 1 to an avatar, 2 to an actor), recalcDestThreshold and landingSuccessDistanceSqr the arrive
// radius and its square, minSafeDistance the animal's scaled radius, safeDistanceSize the approach range, wasJustFlying
// and choseToWalk whether a flight was started or the move walked, forceFly the retry by air, regionExclusive the
// garden region the move keeps to and originalDestination where a move close after a failure approaches from.

#include <algorithm>
#include <cmath>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::move;

namespace {

// The move modes (entityStrategyPinataAnimalMove_s.mode).
constexpr int32_t kModeMoving = 1;
constexpr int32_t kModeTarget = 2;
constexpr int32_t kModePursue = 3;
constexpr int32_t kModeMeander = 4;
constexpr int32_t kModeFailed = 5;
constexpr int32_t kModeArrived = 6;
constexpr int32_t kModeAborted = 7;

// The move types (destMoveType).
constexpr uint32_t kMoveTypeNone = 0;
constexpr uint32_t kMoveTypeWalk = 1;
constexpr uint32_t kMoveTypeFly = 2;
constexpr uint32_t kMoveTypeClimb = 8;

// The kinds of move started (originalTargetCategory): below 3 the fallback destination is the destination itself.
constexpr int32_t kTargetPosition = 0;
constexpr int32_t kTargetAvatar = 1;
constexpr int32_t kTargetActor = 2;
constexpr int32_t kTargetCategories = 3;

// The mind's last exit status: 4 and 5 the goals failed, 5 also clears the rest.
constexpr uint32_t kExitStatusDone = 5;

// The Move strategy's id and its parameters (the record a native loader fills from the installed json): the step the
// avoid size changes by.
constexpr uint32_t kStrategyMove = 1221;

constexpr const char* kMeanderDeviation = "meanderdeviation";
constexpr const char* kMeanderFinalStep = "meanderfinalstep";
constexpr uint32_t kMeanderNameSize = 48;

constexpr float kMinMeanderStep = 16.0f;    // 0x8200843C
constexpr float kFlyHeightMargin = 20.0f;   // 0x8215C718
constexpr float kClimbHeight = 10.0f;       // 0x8210A9F4
constexpr float kFlyHeight = 40.0f;         // 0x820E6E9C
constexpr float kLandMinHeight = 60.0f;     // 0x821611C0
constexpr float kLandMaxHeight = 120.0f;    // 0x821613FC
constexpr float kArriveRadiusScale = 1.5f;  // 0x820F5AA8
constexpr float kApproachRange = 50.0f;     // 0x820E74EC
constexpr float kExtentScale = 2.0f;        // 0x820E6F80
constexpr float kNoRadius = -1.0f;          // 0x820F5ABC: no radius threshold in the context
constexpr float kReachScale = 1.2f;         // 0x821611E8
constexpr float kReachMargin = 6.0f;        // 0x821319B0
constexpr float kRetargetDistanceSq = 256.0f;  // 0x821611CC
constexpr float kLandTime = 60.0f;          // 0x821611C0
constexpr float kTurnScale = 1.1f;          // 0x8212E10C
constexpr float kTurnMargin = 2.0f;         // 0x820E6F80
constexpr float kCloseFactor = 4.0f;        // 0x8216118C

constexpr uint32_t kTagDoctor = 394;

entityStrategyPinataAnimalMove_s& MoveOf(entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_move;
}

// The mind's target (entityMindPinataAnimalInst_s.targetAvatar, guest mind +460).
Ptr<avatar::avatarInst_s>& MindTarget(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->targetAvatar;
}

// The mind's current destination slot.
mlVec& MindDestination(actor::actorMindInst_s* mind) {
  return mind->destinationPositionStack[mind->destinationPositionIndex];
}

// The reach of an avatar: the room its body needs to stand.
float Reach(avatar::avatarInst_s* avatar) {
  return StandSpace(ActorBody(avatar));
}

// The avatar's bounding extent: a float of the first volume record of its model (the record's radius, or the axis x of
// a cylinder record) times the avatar's model scale (z) and scale, made positive; 0 without a model.
enum class ExtentField {
  kRadius,  // the record's +16
  kAxisX,   // the record's +36
};

float Extent(avatar::avatarInst_s* avatar, ExtentField field) {
  const db::dbModel_s* model = avatar->_model.model;
  const db::dbExtent_s* volume = model != nullptr ? model->runtime->unit5.get() : nullptr;
  if (volume == nullptr) {
    return 0.0f;
  }
  const float value = field == ExtentField::kRadius ? volume->boundingSphereRadius : reinterpret_cast<const db::dbVolumeCylinder_s*>(volume)->axis.x;
  return std::fabs(avatar->_model.scale.z * value * avatar->scale.z);
}

// The larger of two sizes, by fsel as the original picks it.
float Larger(float a, float b) {
  return std::max(b, a);
}

// The arrive radius grown by twice the target's extent, and its square.
void GrowArriveRadius(entityStrategyPinataAnimalMoveContext_s* context, float extent) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(context->animalStrategy);
  move.recalcDestThreshold += extent * kExtentScale;
  entityStrategyPinataAnimalMove_s& again = MoveOf(context->animalStrategy);
  const float radius = again.recalcDestThreshold;
  again.landingSuccessDistanceSqr = radius * radius;
}

// A land anywhere goal of the region within the time.
void AddLandAnywhere(actor::actorMindInst_s* mind, int32_t region, float time) {
  auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
  land->extra.runOnlyIfLastGoalFailed = 0;
  land->extra.canLandOnReluctantSurface = 0;
  land->extra._common.flyRegion = region;
  land->extra.timeOutTimer = time;
}

// A set destination to point goal, its safe position check off unless asked.
actor::actorMindGoal_SetDestinationToPoint_s* AddSetDestination(actor::actorMindInst_s* mind, const mlVec& point) {
  auto* goal = GoalAs<actor::actorMindGoal_SetDestinationToPoint_s>(AddGoal(mind, actor::actorMindGoalId_SetDestinationToPoint));
  goal->extra.targetPosition = point;
  return goal;
}

}  // namespace

// entityStrategyPinataAnimalMoveMeanderToDestinationEx(strategy, dest, speed, deviation, finalStep, moveMask,
// walkFlag): unless the animal is close enough already (mode 6), a hovering one lands anywhere first, then it gets
// walking and meanders to dest with the owner's meander range (mode 4). The original returns what its last call left
// in r3: the last close enough test, or the last clear goals call (which returns nothing, here 0).
uint32_t entityStrategyPinataAnimalMoveMeanderToDestinationEx(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* dest, float speed, float deviation, float finalStep, uint32_t unused, uint32_t moveMask, uint32_t walkFlag) {
  (void)unused;
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  const stats::statsActorAnimal_s* owner = ActorStats(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  MindTarget(mind) = nullptr;
  move.originalTargetCategory = kTargetPosition;
  move.forceFly = 0;
  move.destPos = *dest;
  const uint32_t close = support::supportPinataActorIsCloseEnough(actor, &move.destPos);
  if (close != 0) {
    move.mode = kModeArrived;
    return close;
  }
  if (BodyFlags(body)[kFlagHovers] != 0) {
    auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
    land->extra.runOnlyIfLastGoalFailed = 0;
    land->extra.canLandOnReluctantSurface = 0;
    land->extra._common.flyRegion = static_cast<int32_t>(moveMask);
    land->extra.timeOutTimer = kLandMinHeight;
  }
  support::supportPinataActorMindGoalAdd_GetWalkingX(mind, walkFlag);
  AddSetDestination(mind, move.destPos);
  support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  const float maxStep = stats::statsActorMovementGetMeanderMax(&owner->actorCommon.movement);
  const float minStep = stats::statsActorMovementGetMeanderMin(&owner->actorCommon.movement);
  auto* meander = GoalAs<actor::actorMindGoal_MeanderToDestination_s>(actorMindGoalAdd(mind, actor::actorMindGoalId_MeanderToDestination));
  meander->extra.directnessMetricMin = deviation;
  meander->extra.idealPathStepLength = finalStep;
  CopyName(meander->extra.deviationScript, kMeanderNameSize, kMeanderDeviation);
  CopyName(meander->extra.finalStepScript, kMeanderNameSize, kMeanderFinalStep);
  meander->extra.minDeviationAngle = minStep;
  meander->extra.maxDeviationAngle = maxStep;
  meander->extra.legalRegionId = static_cast<int32_t>(moveMask);
  meander->extra.urgency = speed;
  support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  meander->extra.urgency = speed;
  move.mode = kModeMeander;
  return 0;
}
DETIP_NATIVE(sub_824AB8F0, entityStrategyPinataAnimalMoveMeanderToDestinationEx);

// entityStrategyPinataAnimalMoveMeanderToDestination(strategy, dest, speed, deviation, useBody, walkFlag): the meander
// above with the owner's meander step (16 at least) as its final step; a body's ground move types when useBody is set,
// else running.
uint32_t entityStrategyPinataAnimalMoveMeanderToDestination(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* dest, float speed, float deviation, uint32_t unused, int32_t useBody, uint32_t walkFlag) {
  (void)unused;
  avatar::avatarInst_s* actor = Actor(strategy);
  float finalStep = stats::statsActorMovementGetMeanderStep(&JuiceStats(JuiceOf(actor))->actorCommon.movement);
  finalStep = std::max(finalStep, kMinMeanderStep);
  const uint32_t moveMask = useBody != 0 ? GroundMoveMask(ActorBody(actor)) : 2u;
  return entityStrategyPinataAnimalMoveMeanderToDestinationEx(strategy, dest, speed, deviation, finalStep, 0u, moveMask, walkFlag);
}
DETIP_NATIVE(sub_824AB860, entityStrategyPinataAnimalMoveMeanderToDestination);

// entityStrategyPinataAnimalMoveAbort(strategy): the move aborted (mode 7); a move that crossed boundaries puts the
// mind's surface costs back.
void entityStrategyPinataAnimalMoveAbort(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  const uint32_t crossed = move.context.isWillingToCrossBoundaries;
  move.mode = kModeAborted;
  if (crossed != 0) {
    AdjustSurfaceCosts(Mind(strategy), 0);
  }
  move.isMovingCloseAfterFail = 0;
}
DETIP_NATIVE(sub_824AC838, entityStrategyPinataAnimalMoveAbort);

// entityStrategyPinataAnimalMove_meSetMode(strategy, mode): the move mode set; mode 2 keeps where the mind's target
// is, an abort (7) of a move that crossed boundaries puts the surface costs back.
void entityStrategyPinataAnimalMove_meSetMode(entityStrategyPinataAnimalInst_s* strategy, int32_t mode) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  move.mode = mode;
  if (mode == kModeTarget) {
    mlVec pos;
    avatar::avatarPosGet(MindTarget(Mind(strategy)), &pos);
    move.referenceTargetPos = pos;
    return;
  }
  if (mode == kModeAborted && move.context.isWillingToCrossBoundaries != 0) {
    AdjustSurfaceCosts(Mind(strategy), 0);
  }
}
DETIP_NATIVE(sub_824AC8E8, entityStrategyPinataAnimalMove_meSetMode);

// meMoveToDestination(strategy, radius, quick, ignoreObstructions, fromRun): a move that may fly, by an animal that
// can, flies when the destination is far enough (unless the no fly period holds) or when it hovers, wants to perch,
// the destination needs flight or it retries; otherwise any ground move type walks (quick asking for a quick walk).
void meMoveToDestination(entityStrategyPinataAnimalInst_s* strategy, float radius, uint32_t quick, uint32_t ignoreObstructions, uint32_t fromRun) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  uint8_t* flags = ActorBodyFlags(actor);
  flags[kFlagStartFromRun] = fromRun != 0 ? 1 : 0;
  if ((move.moveMask & 2) != 0 && CanFly(actor)) {
    bool fly = false;
    if (flags[kFlagHovers] != 0) {
      fly = true;
    }
    if (flags[kFlagWantsToPerch] != 0) {
      fly = true;
    }
    if (static_cast<uint32_t>(move.destMoveType) == kMoveTypeFly) {
      fly = true;
    }
    if (move.forceFly != 0) {
      fly = true;
    }
    bool far = false;
    const bool noFlyPeriod = move.context.obeyNoFlyPeriod != 0 && reinterpret_cast<entityBodyPinataInst_s*>(Body(strategy))->noFlyTimer > 0.0f;
    if (!noFlyPeriod) {
      far = meIsDestinationFarEnoughToFly(actor, &move.destPos) != 0;
    }
    if (far || fly) {
      meFlyToDestination(strategy, quick);
      return;
    }
  }
  if ((move.moveMask & 0x71) != 0) {
    meWalkToDestination(strategy, quick, ignoreObstructions, radius);
  }
}
DETIP_NATIVE(sub_824ACC18, meMoveToDestination);

// meFlyToDestination(strategy, quick): the animal gets flying; a destination below its floor height plus 20 is walked
// to after all (the move type becomes a walk). A flight pursues the mind's target (mode 3) or flies to the destination
// at height 40, else it lands at the destination.
void meFlyToDestination(entityStrategyPinataAnimalInst_s* strategy, uint32_t quick) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  float flyHeight = 0.0f;
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = quick;
  const hit::HitResult_s& floor = body->_hit.hitResults[0].result;
  if (floor.isValid != 0) {
    flyHeight = floor.point.y;
  }
  if (move.destPos.y < flyHeight + kFlyHeightMargin) {
    move.destMoveType = static_cast<int32_t>(kMoveTypeWalk);
  }
  if (static_cast<uint32_t>(move.destMoveType) == kMoveTypeFly) {
    auto* point = AddSetDestination(mind, move.destPos);
    point->extra.disableSafePosCheck = move.context.makeDestinationSafe == 0 ? 1u : 0u;
    if (move.context.makeDestinationSafe != 0) {
      support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
    }
    if (move.mode == kModePursue) {
      support::supportPinataActorMindGoalAdd_FlyAroundPursueX(mind, MindTarget(mind), kFlyHeight);
    } else {
      support::supportPinataActorMindGoalAdd_FlyToDestinationX(mind, kFlyHeight);
    }
  } else {
    // The original also passes -1 (0x820F5ABC) in f3; the goal does not read it.
    support::supportPinataActorMindGoalAdd_LandAtPointX(mind, &move.destPos, 1u, kLandMinHeight, kLandMaxHeight);
  }
  move.wasJustFlying = 1;
  move.choseToWalk = 0;
}
DETIP_NATIVE(sub_824AD160, meFlyToDestination);

// meInitMove(strategy, pos, moveMask, context): the context copied in (its urgency capped for an animal with babies
// when it allows clipping), the destination (pos, or the mind's current destination), the arrive radii from the body's
// size, the move mask, the garden region to keep to, and the surface costs for crossing boundaries.
void meInitMove(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t moveMask, const entityStrategyPinataAnimalMoveContext_s* context) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (&move.context != context) {
    move.context = *context;
  }
  if (context->allowClipping != 0) {
    float urgency = context->urgency;
    if (support::supportPinataTagClassify(actor->_pinata.tag) == 0 && support::supportPinataMsg_Send_GetBabyCount(actor) != 0) {
      const float cap = stats::statsActorAnimalGetBabyUrgency(JuiceStats(JuiceOf(actor)));
      urgency = std::min(urgency, cap);
    }
    move.context.urgency = urgency;
  }
  if (pos == nullptr) {
    pos = &MindDestination(mind);
  }
  move.destPos = *pos;
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint32_t crossBoundaries = move.context.isWillingToCrossBoundaries;
  const float arrive = BodySize(body) * kArriveRadiusScale;
  move.recalcDestThreshold = arrive;
  move.landingSuccessDistanceSqr = arrive * arrive;
  move.minSafeDistance = BodySize(ActorBody(actor));
  move.safeDistanceSize = kApproachRange;
  move.moveMask = moveMask;
  move.forceFly = 0;
  if (crossBoundaries == 0) {
    actor::actorBodyInst_s* groundBody = ActorBody(actor);
    const uint32_t region = BodyFlags(groundBody)[kFlagResident] != 0 ? 3u : GroundMoveMask(groundBody);
    move.regionExclusive = static_cast<int32_t>(region);
    if (region == 1) {
      move.regionExclusive = 2;
    }
  } else {
    move.regionExclusive = context->forceGardenRegion;
  }
  if (move.context.moveCloseWhenFail != 0 && move.isMovingCloseAfterFail != 0) {
    move.isMovingCloseAfterFail = 0;
  }
  const uint32_t cross = context->isWillingToCrossBoundaries;
  if (cross != 0) {
    AdjustSurfaceCosts(mind, cross);
  }
}
DETIP_NATIVE(sub_824AD298, meInitMove);

// meGetMoveTypeForPosition(context, actor, pos): 1 (walk) for an animal that cannot fly, 2 (fly) for a fly only move;
// else 0 off the astar, 1 when pos is below its astar node's height plus 20, 2 above.
uint32_t meGetMoveTypeForPosition(const entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(actor->scene);
  if (!CanFly(actor)) {
    return kMoveTypeWalk;
  }
  if (context->moveMask == 2) {
    return kMoveTypeFly;
  }
  const int32_t node = scene::sceneAStarGetNodeFromPosition(astar, pos);
  if (node == -1) {
    return kMoveTypeNone;
  }
  const float nodeHeight = GraphNode(app::appSceneGetAStarData(actor->scene), node)->position.y + kFlyHeightMargin;
  if (!(pos->y < nodeHeight)) {
    return kMoveTypeFly;
  }
  return kMoveTypeWalk;
}
DETIP_NATIVE(sub_824AD4D8, meGetMoveTypeForPosition);

// entityStrategyPinataAnimalMove_meGetMoveTypeForActor(context, target): to a hovering target, fly unless it is below
// 10; to a climbing one, climb (8); else walk. The context is not read.
uint32_t entityStrategyPinataAnimalMove_meGetMoveTypeForActor([[maybe_unused]] const entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* target) {
  actor::actorBodyInst_s* body = ActorBody(target);
  if (BodyFlags(body)[kFlagHovers] != 0) {
    mlVec pos;
    avatar::avatarPosGet(body->actor, &pos);
    return pos.y < kClimbHeight ? kMoveTypeWalk : kMoveTypeFly;
  }
  return BodyFlags(body)[kFlagClimbing] != 0 ? kMoveTypeClimb : kMoveTypeWalk;
}
DETIP_NATIVE(sub_824AD590, entityStrategyPinataAnimalMove_meGetMoveTypeForActor);

// meMoveToPosition(context, pos): a move to pos started from the context (pos null: the mind's destination). A move
// that must end somewhere safe and finds no safe destination moves close instead, or fails (mode 5, 0); else the
// animal goes (mode 1) and it is 1. The context can be the strategy's own copy, which meInitMove rewrites, so its
// strategy is read again each time as the original does.
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos) {
  entityStrategyPinataAnimalInst_s* strategy = context->animalStrategy;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  MoveOf(strategy).originalTargetCategory = kTargetPosition;
  meInitMove(context->animalStrategy, pos, context->moveMask, context);
  const uint32_t moveType = meGetMoveTypeForPosition(context, actor, &MoveOf(strategy).destPos);
  MoveOf(context->animalStrategy).destMoveType = static_cast<int32_t>(moveType);
  if (context->makeDestinationSafe != 0 && meSelectDestinationSafe(context->animalStrategy, actor) == 0) {
    if (meMoveCloseAfterFail(context->animalStrategy) != 0) {
      return 1;
    }
    MoveOf(context->animalStrategy).mode = kModeFailed;
    return 0;
  }
  MindTarget(mind) = nullptr;
  meMoveToDestination(context->animalStrategy, context->radiusThreshold, context->startMovingQuickly, context->ignoreObstructions, context->startFromRun);
  MoveOf(context->animalStrategy).mode = kModeMoving;
  return 1;
}
DETIP_NATIVE(sub_824AD620, meMoveToPosition);

// meIsDestinationFarEnoughToFly(actor, pos): 1 for an animal that can fly whose distance to pos is beyond its owner's
// shortest flight. Retail quirk: an actor without stats reads the distance at guest address 936 (here it stays on the
// ground).
int32_t meIsDestinationFarEnoughToFly(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  const stats::statsActorAnimal_s* owner = ActorStats(actor);
  mlVec at;
  avatar::avatarPosGet(actor, &at);
  const mlVec delta = at - *pos;
  if (!CanFly(actor) || owner == nullptr) {
    return 0;
  }
  const float radius = owner->actorCommon.movement.db.fly.minimumFlyDistance;
  const float distanceSq = LengthSq(delta);
  return distanceSq > radius * radius ? 1 : 0;
}
DETIP_NATIVE(sub_824AD6F0, meIsDestinationFarEnoughToFly);

// entityStrategyPinataAnimalMove_meTryMovingAgain(strategy, actor, radius): a walked move that may fly, by an animal
// that can, is tried once more by air: goals cleared, the retry marked and the move restarted (0). 1 when there is
// nothing to retry.
int32_t entityStrategyPinataAnimalMove_meTryMovingAgain(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, float radius) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  if (move.choseToWalk == 0 || move.forceFly != 0) {
    return 1;
  }
  if ((move.moveMask & 2) == 0 || !CanFly(actor)) {
    return 1;
  }
  actor::actorMindGoalListClear(ActorMind(actor));
  move.forceFly = 1;
  meMoveToDestination(strategy, radius, 0, 0, 0);
  return 0;
}
DETIP_NATIVE(sub_824AD7A8, entityStrategyPinataAnimalMove_meTryMovingAgain);

// meHandleCompletedMove(strategy, actor, completed, pos, radius): a completed flight that ended outside the arrive
// radius of pos starts the move again (0); a move that did not complete is tried again. 1 when the move is over.
int32_t meHandleCompletedMove(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, int32_t completed, const ml::mlVec* pos, float radius) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  int32_t over = 0;
  bool restarted = false;
  if (completed != 0 && move.wasJustFlying != 0) {
    const float distanceSq = avatar::avatarPosGetDistanceToPointSqr(actor, pos);
    if (!(distanceSq < move.landingSuccessDistanceSqr)) {
      meMoveToDestination(strategy, radius, 0, 0, 0);
      restarted = true;
    }
  }
  if (!restarted) {
    over = 1;
  }
  if (completed == 0) {
    return entityStrategyPinataAnimalMove_meTryMovingAgain(strategy, actor, radius);
  }
  return over;
}
DETIP_NATIVE(sub_824AD850, meHandleCompletedMove);

// meMoveCloseAfterFail(strategy): once per move that asked for it, an approach point near the destination (moves to a
// position or avatar approach from the destination itself) is moved to instead; 0 when there is none or it was used
// already.
int32_t meMoveCloseAfterFail(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  actor::actorMindInst_s* mind = Mind(strategy);
  if (move.context.moveCloseWhenFail == 0) {
    return 0;
  }
  move.context.moveCloseWhenFail = 0;
  const int32_t category = move.originalTargetCategory;
  move.isMovingCloseAfterFail = 1;
  const uint32_t mode = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces != 0 ? 2u : 1u;
  if (static_cast<uint32_t>(category) < kTargetCategories) {
    move.originalDestination = move.destPos;
  }
  mlVec approach;
  mlVec blocked;
  if (entityStrategyPinataAnimalScoutGenerateApproachPoint(strategy, &approach, &blocked, &move.originalDestination, mode) == 0) {
    return 0;
  }
  move.context.useFrontPosition = 0;
  return meMoveToPosition(&move.context, &approach);
}
DETIP_NATIVE(sub_824AD8F8, meMoveCloseAfterFail);

// entityStrategyPinataAnimalMoveToAvatarX(context, avatar): a move to the avatar's position (no avatar: mode 2 and
// 0), its arrive radius grown by the avatar's extent; a safe destination move that does not use the front position
// uses it when the avatar's stats allow (+684 clear). Like meMoveToPosition it moves close or fails without a safe
// destination; else the animal goes (mode 2, keeping where the mind's target is) and it is 1.
int32_t entityStrategyPinataAnimalMoveToAvatarX(entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* avatar) {
  entityStrategyPinataAnimalInst_s* strategy = context->animalStrategy;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (avatar == nullptr) {
    MindTarget(mind) = nullptr;
    MoveOf(context->animalStrategy).mode = kModeTarget;
    return 0;
  }
  MoveOf(strategy).originalTargetCategory = kTargetAvatar;
  mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  meInitMove(context->animalStrategy, &pos, context->moveMask, context);
  if (context->makeDestinationSafe != 0 && context->useFrontPosition == 0 && JuiceStats(JuiceOf(avatar))->actorCommon.common.hasAStarOccupancy == 0) {
    MoveOf(context->animalStrategy).context.useFrontPosition = 1;
  }
  MindTarget(mind) = avatar;
  GrowArriveRadius(context, Extent(avatar, ExtentField::kRadius));
  const uint32_t moveType = meGetMoveTypeForPosition(context, actor, &MoveOf(strategy).destPos);
  MoveOf(context->animalStrategy).destMoveType = static_cast<int32_t>(moveType);
  if (context->makeDestinationSafe != 0 && meSelectDestinationSafe(context->animalStrategy, actor) == 0) {
    if (meMoveCloseAfterFail(context->animalStrategy) != 0) {
      return 1;
    }
    MoveOf(context->animalStrategy).mode = kModeFailed;
    return 0;
  }
  meMoveToDestination(context->animalStrategy, context->radiusThreshold, context->startMovingQuickly, 0, context->startFromRun);
  entityStrategyPinataAnimalInst_s* moving = context->animalStrategy;
  MoveOf(moving).mode = kModeTarget;
  avatar::avatarPosGet(MindTarget(Mind(moving)), &pos);
  MoveOf(moving).referenceTargetPos = pos;
  return 1;
}
DETIP_NATIVE(sub_824ABAB0, entityStrategyPinataAnimalMoveToAvatarX);

// entityStrategyPinataAnimalMoveToActorX(context, target): a pursuit of another actor (mode 3). Without a radius
// threshold the context gets one from both actors' sizes (1.2 times their sum, plus 6). The target stops affecting
// the astar while the move starts and looks for a safe destination (none: 0); then the arrive radius grows by the
// target's extent and the move type follows the target's.
int32_t entityStrategyPinataAnimalMoveToActorX(entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* target) {
  entityStrategyPinataAnimalInst_s* strategy = context->animalStrategy;
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  move.originalTargetCategory = kTargetActor;
  mlVec pos;
  avatar::avatarPosGet(target, &pos);
  const float actorExtent = Extent(actor, ExtentField::kAxisX);
  const float actorSize = Larger(Reach(actor), actorExtent);
  const float targetExtent = Extent(target, ExtentField::kAxisX);
  const float targetReach = Reach(target);
  if (context->radiusThreshold == kNoRadius) {
    context->radiusThreshold = (Larger(targetReach, targetExtent) + actorSize) * kReachScale + kReachMargin;
  }
  pinataobj::pinataobjAffectAStar(target, 0u);
  meInitMove(strategy, &pos, context->moveMask, context);
  MindTarget(mind) = target;
  int32_t safe = 1;
  if (context->makeDestinationSafe != 0) {
    safe = meSelectDestinationSafe(context->animalStrategy, actor);
  }
  pinataobj::pinataobjAffectAStar(target, 1u);
  if (safe == 0) {
    return 0;
  }
  GrowArriveRadius(context, Extent(target, ExtentField::kRadius));
  const uint32_t moveType = entityStrategyPinataAnimalMove_meGetMoveTypeForActor(nullptr, target);
  move.destMoveType = static_cast<int32_t>(moveType);
  move.isMovingToFlyingTarget = moveType == kMoveTypeFly ? 1u : 0u;
  meMoveToDestination(strategy, context->radiusThreshold, context->startMovingQuickly, 0, context->startFromRun);
  move.mode = kModePursue;
  return 1;
}
DETIP_NATIVE(sub_824ABCA0, entityStrategyPinataAnimalMoveToActorX);

// meSelectDestinationSafe(strategy, actor): 1 at once when pursuing a flyer while hovering. Else, with the path
// objects of the actor and the mind's target out of the way (their extra cost zones cleared) and the surface costs
// crossing boundaries if the move may, a safe destination is searched: in front of the target when the move uses
// the front position, else in sectors around the destination facing away from the actor, kept to the garden region
// when the animal is on the ground and the region matches its own. None found fails the move (mode 5).
int32_t meSelectDestinationSafe(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* own = Actor(strategy);
  const uint8_t hovers = ActorBodyFlags(actor)[kFlagHovers];
  actor::actorMindInst_s* mind = ActorMind(own);
  avatar::avatarInst_s* target = MindTarget(mind);
  if (move.isMovingToFlyingTarget != 0 && ActorBodyFlags(own)[kFlagHovers] != 0) {
    return 1;
  }
  const mlVec destination = move.destPos;
  mlVec at;
  avatar::avatarPosGet(actor, &at);
  const mlVec away = at - destination;
  float yaw = 0.0f;
  ml::mlVecGetYaw(&away, &yaw);
  scene::scenePathObject_s* zone = PathObject(actor);
  scene::scenePathObjectClearExtraCostZone(zone);
  scene::scenePathObject_s* targetZone = nullptr;
  if (target != nullptr) {
    targetZone = PathObject(target);
    if (targetZone != nullptr) {
      scene::scenePathObjectClearExtraCostZone(targetZone);
    }
  }
  if (move.context.isWillingToCrossBoundaries != 0) {
    AdjustSurfaceCosts(mind, 1);
  }
  uint32_t keepRegion = 0;
  if (hovers == 0 && move.context.isWillingToCrossBoundaries == 0) {
    keepRegion = move.regionExclusive == static_cast<int32_t>(GroundMoveMask(ActorBody(actor))) ? 1u : 0u;
  }
  const uint32_t region = static_cast<uint32_t>(move.regionExclusive);
  int32_t found = 0;
  if (move.context.useFrontPosition != 0) {
    actor::actorBodyInst_s* body = Body(strategy);
    const float reach = BodySize(body) * kExtentScale;
    found = support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &move.destPos, nullptr, target, keepRegion, region, 0.0f, reach);
  } else {
    const float range = move.safeDistanceSize + move.minSafeDistance;
    found = static_cast<int32_t>(support::supportPinataActorStrategyDestinationSelectSafePointSectorExpand(strategy, &move.destPos, &destination, keepRegion, region, yaw, 0.0f, range));
  }
  if (found == 0) {
    move.mode = kModeFailed;
  }
  scene::scenePathObjectSetExtraCostZone(zone);
  if (targetZone != nullptr) {
    scene::scenePathObjectSetExtraCostZone(targetZone);
  }
  return found;
}
DETIP_NATIVE(sub_824AC9B0, meSelectDestinationSafe);

// entityStrategyPinataAnimalMove_meCanMatchMoveMode(strategy, mask): 0 when the mask asks for flight (2) the animal
// cannot do, or for going home (8) without a home or without sleeping there; else 1.
int32_t entityStrategyPinataAnimalMove_meCanMatchMoveMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mask) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(Actor(strategy));
  if ((mask & 2) != 0 && (juice->runtime.hasFlagsTo & kJuiceCanFly) == 0) {
    return 0;
  }
  if ((mask & 8) != 0) {
    const stats::statsActorAnimal_s* owner = JuiceStats(juice);
    if (owner->actorCommon.movement.db.climb.climbSize == 3 || ((juice->runtime.hasFlagsTo >> kJuiceSleepsAtHomeShift) & 1) == 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_824AD9C0, entityStrategyPinataAnimalMove_meCanMatchMoveMode);

// entityStrategyPinataAnimalMoveContext_Serialise(stream, context): a move context (84 bytes), its fields in order:
// the strategy, then every option of the move.
int32_t entityStrategyPinataAnimalMoveContext_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalMoveContext_s* context) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, 84);
  RWPointer(stream, &context->animalStrategy, "animalStrategy");
  RWInt(stream, &context->moveMask, "moveMask");
  RWFloat(stream, &context->urgency, "urgency");
  RWBool(stream, &context->decel, "decel");
  RWBool(stream, &context->isPlayerDirected, "isPlayerDirected");
  RWBool(stream, &context->allowClipping, "allowClipping");
  RWBool(stream, &context->ignoreActorOccupancy, "ignoreActorOccupancy");
  RWFloat(stream, &context->radiusThreshold, "radiusThreshold");
  RWBool(stream, &context->isWillingToCrossBoundaries, "isWillingToCrossBoundaries");
  RWBool(stream, &context->startMovingQuickly, "startMovingQuickly");
  RWInt(stream, &context->forceGardenRegion, "forceGardenRegion");
  RWBool(stream, &context->finishWhenStationary, "finishWhenStationary");
  RWBool(stream, &context->ignoreObstructions, "ignoreObstructions");
  RWBool(stream, &context->makeDestinationSafe, "makeDestinationSafe");
  RWBool(stream, &context->useFrontPosition, "useFrontPosition");
  RWInt(stream, &context->selectPointGrabFlags, "selectPointGrabFlags");
  RWBool(stream, &context->moveCloseWhenFail, "moveCloseWhenFail");
  RWBool(stream, &context->failIfCantMatchTargetMoveMode, "failIfCantMatchTargetMoveMode");
  RWBool(stream, &context->obeyNoFlyPeriod, "obeyNoFlyPeriod");
  RWBool(stream, &context->ignoreCloseEnoughCheck, "ignoreCloseEnoughCheck");
  RWBool(stream, &context->startFromRun, "startFromRun");
  return 1;
}
DETIP_NATIVE(sub_824ADA38, entityStrategyPinataAnimalMoveContext_Serialise);

// entityStrategyPinataAnimalMove_Serialise(stream, move): the move state (200 bytes): what it moves to, its context,
// the destination and the flags of the move under way.
int32_t entityStrategyPinataAnimalMove_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalMove_s* move) {
  using namespace serialise;
  constexpr uint32_t kNodeMoveContext = static_cast<uint32_t>(-22511);  // entityStrategyPinataAnimalMoveContext_s
  serialiseStreamSetStructureSizeIfUnset(stream, 200);
  RWIntLeaveSuccess(stream, &move->originalTargetCategory, "originalTargetCategory");
  RWInt(stream, &move->moveMask, "moveMask");
  RWIntLeaveSuccess(stream, &move->destMoveType, "destMoveType");
  RWStructure(stream, &move->context, "context", kNodeMoveContext, 1, entityStrategyPinataAnimalMoveContext_Serialise);
  RWStructure(stream, &move->destPos, "destPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &move->referenceTargetPos, "referenceTargetPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &move->recalcDestThreshold, "recalcDestThreshold");
  RWFloat(stream, &move->landingSuccessDistanceSqr, "landingSuccessDistanceSqr");
  RWFloat(stream, &move->minSafeDistance, "minSafeDistance");
  RWFloat(stream, &move->safeDistanceSize, "safeDistanceSize");
  RWInt(stream, &move->mode, "mode");
  RWBool(stream, &move->moveToTargetAvatar, "moveToTargetAvatar");
  RWBool(stream, &move->isMovingOffSolidSurface, "isMovingOffSolidSurface");
  RWBool(stream, &move->wasJustFlying, "wasJustFlying");
  RWBool(stream, &move->choseToWalk, "choseToWalk");
  RWBool(stream, &move->forceFly, "forceFly");
  RWBool(stream, &move->isWillingToCrossBoundaries, "isWillingToCrossBoundaries");
  RWIntLeaveSuccess(stream, &move->regionExclusive, "regionExclusive");
  RWBool(stream, &move->finishWhenStationary, "finishWhenStationary");
  RWInt(stream, &move->selectPointGrabFlags, "selectPointGrabFlags");
  RWBool(stream, &move->isMovingCloseAfterFail, "isMovingCloseAfterFail");
  RWStructure(stream, &move->originalDestination, "originalDestination", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &move->isMovingToFlyingTarget, "isMovingToFlyingTarget");
  return 1;
}
DETIP_NATIVE(sub_824AE0A0, entityStrategyPinataAnimalMove_Serialise);

namespace {

// The mind's goals failed (exit status 4 or 5).
bool GoalsFailed(actor::actorMindInst_s* mind) {
  const uint32_t status = mind->_goal.lastExitStatus;
  return status >= 4 && status <= 5;
}

// Whether the mind's goals ran out; then out says whether they succeeded.
bool GoalsDone(actor::actorMindInst_s* mind, uint32_t* out) {
  if (!GoalListEmpty(mind)) {
    return false;
  }
  *out = GoalsFailed(mind) ? 0u : 1u;
  return true;
}

// The destination written into the mind's current destination slot.
void StoreMindDestination(const entityStrategyPinataAnimalMove_s& move, actor::actorMindInst_s* mind) {
  MindDestination(mind) = move.destPos;
}

// Mode 2: a move to the mind's target. Outside the region it keeps to (when it keeps to one) it gives up; the target is
// ignored by the path; once within the arrive radius the move ends with the goals; else the destination follows it
// (and where it was when it moved 16 away), and a changed move type or a far move starts again, an unsafe destination
// is chosen again or the move retried. -1 gives up.
int32_t TickToTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, uint32_t* out, mlVec& pos, float radius) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* target = MindTarget(mind);
  avatar::avatarPosGet(target, &pos);
  const int32_t region = move.regionExclusive;
  if (region != 0) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(target);
    garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
    if (garden::gardenRegionContainsPosition(app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden)), &pos, static_cast<uint32_t>(region)) == 0) {
      return -1;
    }
  }
  entityMindPinataAnimalPathIgnoreAdd(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), target);
  const float arrive = move.recalcDestThreshold;
  if (!(DistanceSq(move.destPos, pos) > arrive * arrive)) {
    return GoalsDone(mind, out) ? 1 : 0;
  }
  move.destPos = pos;
  bool movedFar = false;
  if (DistanceSq(move.referenceTargetPos, pos) > kRetargetDistanceSq) {
    move.referenceTargetPos = pos;
    movedFar = true;
  }
  const uint32_t type = meGetMoveTypeForPosition(&move.context, actor, &move.destPos);
  if (move.context.failIfCantMatchTargetMoveMode != 0 && entityStrategyPinataAnimalMove_meCanMatchMoveMode(strategy, type) == 0) {
    return -1;
  }
  if (static_cast<int32_t>(type) != move.destMoveType || movedFar) {
    move.destMoveType = static_cast<int32_t>(type);
    actor::actorMindGoalListClear(mind);
    if (meSelectDestinationSafe(strategy, actor) == 0) {
      *out = 0;
      return 1;
    }
    meMoveToDestination(strategy, radius, 0, 0, 0);
    return 0;
  }
  if (support::supportPinataAStarIsWpSafeForActorX(actor, &move.destPos, 0u) != 0) {
    return 0;
  }
  if (meSelectDestinationSafe(strategy, actor) != 0) {
    StoreMindDestination(move, mind);
    return GoalsDone(mind, out) ? 1 : 0;
  }
  const int32_t again = entityStrategyPinataAnimalMove_meTryMovingAgain(strategy, actor, radius);
  if (again == 0) {
    *out = 0;
  }
  return again;
}

// Mode 3: a pursuit of the mind's target. The target is ignored by the path and its move type followed (whether it is
// flown to kept); within the arrive radius with the type unchanged the move completes with the goals; else the
// destination follows and a changed type or a far flight starts the move again, otherwise the destination is chosen
// safe again and, with the goals run out, the move completes. -1 gives up.
int32_t TickPursue(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, uint32_t* out, mlVec& pos, float radius) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* target = MindTarget(mind);
  entityMindPinataAnimalPathIgnoreAdd(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), target);
  avatar::avatarPosGet(target, &pos);
  const uint32_t type = entityStrategyPinataAnimalMove_meGetMoveTypeForActor(nullptr, target);
  const bool changed = static_cast<uint32_t>(move.destMoveType) != type;
  move.destMoveType = static_cast<int32_t>(type);
  if (changed) {
    move.isMovingToFlyingTarget = type == kMoveTypeFly ? 1u : 0u;
  }
  if (move.context.failIfCantMatchTargetMoveMode != 0 && entityStrategyPinataAnimalMove_meCanMatchMoveMode(strategy, type) == 0) {
    return -1;
  }
  const mlVec place = pos;
  const float arrive = move.recalcDestThreshold;
  const bool far = DistanceSq(place, move.destPos) > arrive * arrive;
  const auto complete = [&] {
    return meHandleCompletedMove(strategy, actor, static_cast<int32_t>(*out), &pos, radius);
  };
  if (!changed && !far) {
    if (!GoalListEmpty(mind)) {
      return 0;
    }
    *out = GoalsFailed(mind) ? 0u : 1u;
    return complete();
  }
  const bool fly = meIsDestinationFarEnoughToFly(actor, &move.destPos) != 0;
  move.destPos = place;
  if (changed || fly) {
    actor::actorMindGoalListClear(mind);
    if (meSelectDestinationSafe(strategy, actor) == 0) {
      return -1;
    }
    meMoveToDestination(strategy, radius, 0, 0, 0);
    return 0;
  }
  if (meSelectDestinationSafe(strategy, actor) == 0) {
    return -1;
  }
  if (!GoalListEmpty(mind)) {
    StoreMindDestination(move, mind);
    return 0;
  }
  *out = GoalsFailed(mind) ? 0u : 1u;
  return complete();
}

// The avoid size's step on the actor's frame slot: whether this tick is the slot's (the scene's tick count mod 32).
bool OnFrameSlot(avatar::avatarInst_s* actor, uint8_t slot) {
  const uint32_t ticks = app::appSceneGetElapsedTicks(scene::scenePinataGetFlagsScene(PinataWorkspace(actor->scene)));
  return ((ticks ^ slot) & 0x1F) == 0;
}

}  // namespace

// entityStrategyPinataAnimalMoveTickX(strategy, out): one tick of the strategy's move: 1 once it ended, out saying
// whether it reached its destination (an arrived or aborted move ends at once, out 1). The avoid size steps on the
// actor's frame slots; by mode the goals are followed (1), the target followed (2) or pursued (3), a meander ends with
// its goals (4, aborting when they did not fail), and a failed move (5) puts the surface costs back. An ended move
// that reached its destination is aborted (7) unless it moved close after a failure and is not close enough; a failed
// one may move close instead (then the tick says it goes on). A target the move gave up on is avoided by the body. A
// flight that lands at the end adds the landing within 60 seconds and a stand.
int32_t entityStrategyPinataAnimalMoveTickX(entityStrategyPinataAnimalInst_s* strategy, uint32_t* out) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  const float radius = move.context.radiusThreshold;
  actor::actorMindInst_s* mind = ActorMind(actor);
  const auto* params = static_cast<const entityStrategyPinataAnimalIdMoveParams_s*>(static_cast<const void*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyMove)));
  const int32_t mode = move.mode;
  if (mode >= kModeArrived && mode <= kModeAborted) {
    *out = 1;
    return 1;
  }
  const uint32_t avoid = static_cast<uint32_t>(strategy->_trample.enabledMask);
  if ((avoid & 1) != 0 && OnFrameSlot(actor, move.avoidGrowSlot)) {
    support::supportPinataActorAvoidLogicalSizeUpdate(actor, static_cast<int32_t>(params->avoidStep));
  }
  if ((static_cast<uint32_t>(strategy->_trample.enabledMask) & 2) != 0 && OnFrameSlot(actor, move.avoidShrinkSlot)) {
    support::supportPinataActorAvoidLogicalSizeUpdate(actor, -static_cast<int32_t>(params->avoidStep));
  }
  mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  *out = 1;
  int32_t ended = 0;
  bool followedTarget = false;
  switch (move.mode) {
    case 0:
      *out = 0;
      ended = 1;
      break;
    case kModeMoving:
      if (GoalsDone(mind, out)) {
        ended = 1;
        if (*out == 0) {
          ended = entityStrategyPinataAnimalMove_meTryMovingAgain(strategy, actor, radius);
        }
      }
      break;
    case kModeTarget:
      followedTarget = true;
      ended = MindTarget(mind) != nullptr ? TickToTarget(strategy, actor, mind, out, pos, radius) : -1;
      break;
    case kModePursue:
      followedTarget = true;
      ended = MindTarget(mind) != nullptr ? TickPursue(strategy, actor, mind, out, pos, radius) : -1;
      break;
    case kModeMeander:
      if (mind->_goal.lastExitStatus == kExitStatusDone) {
        actor::actorMindGoalListClear(mind);
      }
      if (!GoalListEmpty(mind)) {
        break;
      }
      if (GoalsFailed(mind)) {
        *out = 0;
      } else {
        entityStrategyPinataAnimalMove_meSetMode(strategy, kModeAborted);
      }
      ended = 1;
      break;
    case kModeFailed:
      actor::actorMindGoalListClear(mind);
      ended = 1;
      *out = 0;
      if (move.context.isWillingToCrossBoundaries != 0) {
        AdjustSurfaceCosts(Mind(strategy), 0);
      }
      break;
    case kModeArrived:
    case kModeAborted:
      ended = 1;
      break;
    default:
      break;
  }
  if (ended < 0) {
    // The move gave up: no mode, out 0.
    move.mode = 0;
    *out = 0;
    ended = 1;
  }
  if (move.mode != kModeAborted && ended != 0) {
    if (*out != 0) {
      bool abort = true;
      if (move.isMovingCloseAfterFail != 0) {
        const uint32_t ignoreClose = move.context.ignoreCloseEnoughCheck;
        move.isMovingCloseAfterFail = 0;
        abort = ignoreClose == 0 && support::supportPinataActorIsCloseEnough(actor, &move.originalDestination) != 0;
      }
      if (abort) {
        entityStrategyPinataAnimalMove_meSetMode(strategy, kModeAborted);
      } else {
        *out = 0;
        move.mode = 0;
      }
    } else if (meMoveCloseAfterFail(strategy) != 0) {
      *out = 1;
      return 0;
    } else {
      move.mode = 0;
    }
  }
  if (ended == 0) {
    if (followedTarget) {
      avatar::avatarInst_s* target = MindTarget(mind);
      auto* contact = static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(&reinterpret_cast<entityBodyPinataInst_s*>(ActorBody(actor))->_deflect.anticipatedContacts));
      *contact = target;
    }
    return 0;
  }
  if (move.context.finishWhenStationary == 0) {
    return ended;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  uint8_t* flags = BodyFlags(body);
  if (flags[kFlagLandsAfterMove] == 0) {
    return ended;
  }
  if (flags[kFlagHovers] == 0) {
    return 0;
  }
  if (!GoalListEmpty(mind)) {
    return ended;
  }
  int32_t region = move.regionExclusive;
  if (region == 0) {
    region = flags[kFlagInGarden] != 0 ? 3 : (flags[kFlagRunning] != 0 ? 2 : 1);
  }
  AddLandAnywhere(mind, region, kLandTime);
  AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  return ended;
}
DETIP_NATIVE(sub_824ABFC8, entityStrategyPinataAnimalMoveTickX);

namespace {

// The doctor stands where the A* node under him leaves less room than he needs: then he does not turn first.
bool DoctorHasNoRoom(avatar::avatarInst_s* actor) {
  const astar::aStarData_s* data = PathSearch(actor)->data;
  mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  int32_t node = 0;
  astar::aStarDataPPGetClosestNodeToPosition(data, &pos, &node);
  const float room = GraphNode(app::appSceneGetAStarData(actor->scene), node)->freeSpaceRadius;
  if (room == 0.0f) {
    return false;
  }
  const float space = support::supportPinataActorGetStandSpaceForFreeSpace(actor);
  return space > room;
}

// The walk's goals: strafing, or walking (on tiptoe when asked); the destination set (its safe position check off
// unless the destination is to be safe); then, avoiding obstructions, a surface aware walk (concentrating when asked),
// else a direct walk at the head of the goals; each finished on the move's exit status with its radius, speed and
// options.
void AddWalkGoals(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, uint32_t walkFlag, uint32_t ignoreObstructions, float radius) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  if ((move.moveMask & 0x20) != 0) {
    AddTransitionGoal(mind, kTransitionStrafe);
  } else {
    actor::actorMindGoal_s* walking = support::supportPinataActorMindGoalAdd_GetWalkingX(mind, walkFlag);
    if ((move.moveMask & 0x10) != 0) {
      GoalAs<actor::actorMindGoal_GetWalking_s>(walking)->extra.allowTiptoe = 1;
      AddTransitionGoal(mind, kTransitionTiptoe);
    }
  }
  auto* point = AddSetDestination(mind, move.destPos);
  point->extra.disableSafePosCheck = move.context.makeDestinationSafe == 0 ? 1u : 0u;
  if (move.context.makeDestinationSafe != 0) {
    support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  }
  const bool concentrate = (move.moveMask & 0x40) != 0;
  actor::actorMindGoal_WalkToDestinationSurfaceAware_Extra_s* walk;
  if (ignoreObstructions == 0) {
    if (concentrate) {
      AddTransitionGoal(mind, kTransitionConcentrate);
    }
    actor::actorMindGoal_s* goal = support::supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(mind, move.context.isPlayerDirected, 0u, move.context.urgency);
    walk = &GoalAs<actor::actorMindGoal_WalkToDestinationSurfaceAware_s>(goal)->extra;
  } else {
    if (concentrate) {
      AddTransitionGoal(mind, kTransitionConcentrate);
    }
    const float speed = move.context.urgency;
    actor::actorMindGoal_s* goal = actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_WalkToDestinationIgnoreObstructions);
    walk = &GoalAs<actor::actorMindGoal_WalkToDestinationIgnoreObstructions_s>(goal)->extra._walkToDest;
    support::meInitDefault_WalkToCommon(mind, &walk->walkTo, speed);
  }
  support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  if (!(radius < 0.0f)) {
    walk->walkTo.distThreshold = radius;
  }
  walk->walkTo.rndFracTopSpeed.min = walk->walkTo.rndFracTopSpeed.max;
  if (move.context.decel == 0) {
    walk->walkTo.distBeforeDecel = 0.0f;
  }
  walk->failIfDestinationOccupied = 0;
  walk->ignoreActorOccupancy = move.context.ignoreActorOccupancy;
  walk->walkTo.ignoreUnsafeDest = move.context.makeDestinationSafe == 0 ? 1u : 0u;
}

}  // namespace

// meWalkToDestination(strategy, walkFlag, ignoreObstructions, radius): a walk to the move's destination. A hovering
// animal lands first (in the move's region, else the destination's). Unless the move ignores closeness, an animal
// already close (or closer to the mind's target than the destination is) does not walk. It turns to face the
// destination first when the turning circle (for a body that turns wide) or the distance (within four times its
// clearance) asks for it, or when it does not walk, except a doctor without room to turn. The move then counts as
// walking, not flying. The original's r4 and r5 are not read.
void meWalkToDestination(entityStrategyPinataAnimalInst_s* strategy, uint32_t walkFlag, uint32_t ignoreObstructions, float radius) {
  entityStrategyPinataAnimalMove_s& move = MoveOf(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  uint8_t* flags = BodyFlags(body);
  bool walk = true;
  if (flags[kFlagHovers] != 0) {
    int32_t region = move.regionExclusive;
    if (region == 0) {
      region = garden::gardenRegionGetRegionIdFromPosition(JuiceOf(actor)->garden, &move.destPos);
    }
    AddLandAnywhere(mind, region, kLandTime);
  }
  if (move.context.ignoreCloseEnoughCheck == 0) {
    avatar::avatarInst_s* target = MindTarget(mind);
    if (target != nullptr && support::supportPinataActorIsCloserToTargetThanDestinationIs(actor, target, &move.destPos) != 0) {
      walk = false;
    }
    if (support::supportPinataActorIsCloseEnough(actor, &move.destPos) != 0) {
      walk = false;
    }
  }
  const bool turnsWide = flags[kFlagTurnsWide] != 0;
  avatar::avatarInst_s* self = body->actor;
  const float smallestRadius = reinterpret_cast<entityBodyPinataInst_s*>(body)->_turningCircle.smallestRadius;
  bool turnFirst;
  if (!turnsWide) {
    const float clearance = (smallestRadius * kTurnScale + kTurnMargin) * self->scale.z;
    const float least = std::max(kTurnMargin, clearance);
    mlVec pos;
    avatar::avatarPosGet(actor, &pos);
    const float reach = least * kCloseFactor;
    const bool near = DistanceSq(pos, move.destPos) < reach * reach;
    turnFirst = near || !walk;
    if (turnFirst && actor->_pinata.tag == static_cast<int32_t>(kTagDoctor) && DoctorHasNoRoom(actor)) {
      turnFirst = false;
    }
  } else {
    const float clearance = (smallestRadius * kTurnScale + kTurnMargin) * self->scale.z;
    const float circle = support::supportActorMoveCalculateRequiredTurningCircle(actor, &move.destPos, move.context.radiusThreshold, 1u);
    const float least = std::max(kTurnMargin, clearance);
    turnFirst = circle < least || !walk;
  }
  if (turnFirst) {
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &move.destPos, 0u);
  }
  if (walk) {
    AddWalkGoals(strategy, mind, walkFlag, ignoreObstructions, radius);
  }
  move.wasJustFlying = 0;
  move.choseToWalk = 1;
}
DETIP_NATIVE(sub_824ACD58, meWalkToDestination);

}  // namespace detip::native::entity

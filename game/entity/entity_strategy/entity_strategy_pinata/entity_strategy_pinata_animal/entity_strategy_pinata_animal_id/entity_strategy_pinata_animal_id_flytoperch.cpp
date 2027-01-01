// entity_strategy_pinata_animal_id_flytoperch, native: the FlyToPerch strategy: a flying animal looks for a flight
// target ahead of it, flies there and lands, then perches or picks something else to do (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_flytoperch.cpp).

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kInterruptMask = 0x10000080;

constexpr int32_t kStateLand = 40;
constexpr int32_t kStatePerch = 43;
constexpr int32_t kStateHover = 57;
constexpr int32_t kStateFly = 58;
constexpr int32_t kStateDone = 134;

constexpr int32_t kStrategyIdPerch = 1147;
constexpr int32_t kStrategyIdFlyToPerch = 1100;
constexpr int32_t kTryOnPurpose = 1;  // the strategy's _now.when: offered on purpose (the hover test is skipped)

constexpr uint32_t kTargetType = 4;   // the kind of flight target looked for
constexpr uint32_t kLandNearType = 7;
constexpr uint32_t kTargetSearchMode = 3;
constexpr uint32_t kHasFlagsFly = 0x2;

constexpr uint32_t kBodyWantsToPerch = 1045;
constexpr uint32_t kBodyLandsNear = 1062;  // the animal lands close by rather than at a far target

constexpr float kSearchRange = 9999.0f;  // 0x8216198C
constexpr float kLandMin = 60.0f;        // 0x821611C0
constexpr float kLandMax = 120.0f;       // 0x821613FC
constexpr float kLandNearMin = 10.0f;    // 0x8210A9F4
constexpr float kLandNearMax = 20.0f;    // 0x8215C718
constexpr float kBlockTime = 3.0f;       // 0x8212B3DC

// The mind of the body's own actor, as the sub states reach it.
actor::actorMindInst_s* BodyMind(actor::actorBodyInst_s* body) {
  return ActorMind(body->actor);
}

// The hover: a climb around goal (20) going both ways (2, 2) with no stops.
void AddHoverGoal(actor::actorMindInst_s* mind) {
  actor::actorMindGoal_ClimbAround_Extra_s& extra = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround))->extra;
  extra.direction = 2;
  extra.postEscapeDirection = 2;
  extra.stopMinTime = 0.0f;
  extra.stopMaxTime = 0.0f;
}

// The fly sub state's goals: a land target generated in the perch group, the goals cleared once the last one exits,
// take off, then land at the target 60 to 120 away.
void AddFlyGoals(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  Ptr<ds::dsHandleUnit_s> group = strategy->handle_1360;
  support::supportPinataActorMindGoalAdd_GenerateLandTarget(mind, kTargetType, &group, 0, -1.0f);
  support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
  group = strategy->handle_1360;
  support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, kTargetType, &group, 0, kTargetSearchMode, kLandMin, kLandMax, 0.0f);
}

}  // namespace

// entityStrategyPinataAnimalIdFlyToPerch_meSetSubState(strategy, body, state): the sub state and its goals. Land: the
// goals cleared, a landing close by when the body asks for it, stand, play the disappointed transition and wait to
// stand. Hover: a hover goal. Fly: the fly goals.
void entityStrategyPinataAnimalIdFlyToPerch_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body, int32_t state) {
  actor::actorMindInst_s* mind = BodyMind(body);
  strategy->subState = state;
  if (state == kStateLand) {
    actor::actorMindGoalListClear(mind);
    if (BodyFlagAt(body, kBodyLandsNear) != 0) {
      const Ptr<ds::dsHandleUnit_s> anyGroup = nullptr;
      support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, kLandNearType, &anyGroup, 0, kTargetSearchMode, kLandNearMin, kLandNearMax, -1.0f);
    }
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    AddTransitionThenStand(mind, kTransitionDisappoint);
  } else if (state == kStateHover) {
    AddHoverGoal(mind);
  } else if (state == kStateFly) {
    AddFlyGoals(strategy, mind);
  }
}
DETIP_NATIVE(sub_8245BA08, entityStrategyPinataAnimalIdFlyToPerch_meSetSubState);

// entityStrategyPinataAnimalIdFlyToPerchCanDo(strategy): 1 for an animal that can fly, whose stats make it a flyer,
// that is not hovering (unless offered on purpose) and not perching already, else 0. Retail quirk: an animal without
// stats reads its flyer flag at guest address 944; natively that reads as not a flyer.
float entityStrategyPinataAnimalIdFlyToPerchCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const stats::statsManagerUnit_s* unit = Juice(actor)->statsUnit;
  const stats::statsActorCommon_s* stats = unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(static_cast<const stats::statsCommon_s*>(unit->common)) : nullptr;
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kHasFlagsFly) == 0) {
    return 0.0f;
  }
  if (stats == nullptr || stats::statsActorCommonGetCanFly(stats) == 0) {
    return 0.0f;
  }
  if (strategy->_now.when != kTryOnPurpose && EntityBody(ActorBody(actor))->noFlyTimer > 0.0f) {
    return 0.0f;
  }
  if (static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyIdPerch) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8245BBC0, entityStrategyPinataAnimalIdFlyToPerchCanDo);

// entityStrategyPinataAnimalIdFlyToPerchIntendToDo(strategy): a noticed group becomes the perch group (the noticed
// handle released); 1 when a flight target lies ahead, in the perch group or anywhere without one, else 0.
float entityStrategyPinataAnimalIdFlyToPerchIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ds::dsHandleWorkspace_s* pool = TargetHandlePool(actor);
  Ptr<ds::dsHandleUnit_s>& noticed = strategy->_selectorTryToDoTargets.handle;
  AssignHandle(pool, &strategy->handle_1360, noticed);
  ReleaseHandle(TargetHandlePool(actor), &noticed);
  Ptr<ds::dsHandleUnit_s> found = nullptr;
  uint32_t ahead = 0;
  const Ptr<ds::dsHandleUnit_s>* target;
  if (strategy->handle_1360 != nullptr) {
    const Ptr<ds::dsHandleUnit_s> group = strategy->handle_1360;
    target = support::supportPinataFlightTargetFindNearestForwardInGroup(&found, actor, &group, kTargetType, -1.0f, kSearchRange, kTargetSearchMode, &ahead);
  } else {
    target = support::supportPinataFlightTargetFindNearestForward(&found, actor, kTargetType, -1.0f, kSearchRange, kTargetSearchMode, &ahead);
  }
  return *target != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8245BC48, entityStrategyPinataAnimalIdFlyToPerchIntendToDo);

// entityStrategyPinataAnimalIdFlyToPerchInit(strategy): the fly sub state.
void entityStrategyPinataAnimalIdFlyToPerchInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = BodyMind(Body(strategy));
  strategy->subState = kStateFly;
  AddFlyGoals(strategy, mind);
}
DETIP_NATIVE(sub_8245BD48, entityStrategyPinataAnimalIdFlyToPerchInit);

// entityStrategyPinataAnimalIdFlyToPerchTick(strategy): the interrupts handled, then by sub state once the goals ran
// out: landed or done, something else to do; flying, perch when the body wants to, else hover when it lands close by,
// else block this strategy for 3 seconds and do something else; hovering, perch or land; perching, land when the
// perch strategy is not taken.
void entityStrategyPinataAnimalIdFlyToPerchTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  switch (strategy->subState) {
    case kStateLand:
    case kStateDone:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    case kStatePerch:
      if (TryToDo(strategy, kStrategyIdPerch) == 0) {
        entityStrategyPinataAnimalIdFlyToPerch_meSetSubState(strategy, body, kStateLand);
      }
      return;
    case kStateHover:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlagAt(body, kBodyWantsToPerch) != 0) {
        strategy->subState = kStatePerch;
        return;
      }
      entityStrategyPinataAnimalIdFlyToPerch_meSetSubState(strategy, body, kStateLand);
      return;
    case kStateFly:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlagAt(body, kBodyWantsToPerch) != 0) {
        strategy->subState = kStatePerch;
        return;
      }
      if (BodyFlagAt(body, kBodyLandsNear) != 0) {
        actor::actorMindInst_s* bodyMind = BodyMind(body);
        strategy->subState = kStateHover;
        AddHoverGoal(bodyMind);
        return;
      }
      BlockForTime(strategy, kStrategyIdFlyToPerch, kBlockTime);
      DoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8245BE10, entityStrategyPinataAnimalIdFlyToPerchTick);

}  // namespace detip::native::entity

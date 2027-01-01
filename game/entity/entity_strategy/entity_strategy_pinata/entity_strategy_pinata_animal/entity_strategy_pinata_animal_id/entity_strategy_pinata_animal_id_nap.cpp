// entity_strategy_pinata_animal_id_nap, native: the Nap strategy: an animal takes a nap (its Init is
// IMapSleepingGround's too).

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr uint32_t kSubStateStart = 43;
constexpr uint32_t kSubStateWait = 48;
constexpr uint32_t kSubStateSleeping = 132;
constexpr uint32_t kSubStateWoken = 160;
constexpr uint32_t kSubStateDisturbed = 161;

constexpr uint32_t kInterruptNap = 0x10001000;  // what wakes a napping animal
constexpr uint32_t kInterruptDisturbed = 0x10004000;
constexpr uint32_t kBodyStatePerched = 101;     // the body's state while perched
constexpr uint32_t kBodyWokenUp = 1064;         // body flag
constexpr uint32_t kBodyInGarden = 1139;        // body flag
constexpr uint32_t kBodyTired = 1120;           // body flag
constexpr uint32_t kBodyNapping = 1089;         // body flag
constexpr uint32_t kFlagNaps = 0x8;             // the juice's runtime flags: the animal naps

constexpr float kLandSeconds = 60.0f;  // 0x821611C0

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  meDozeSetSubState(strategy, subState);
}

}  // namespace

// entityStrategyPinataAnimalIdNapInit(strategy) (IMapSleepingGround's too): the shared sleep start.
void entityStrategyPinataAnimalIdNapInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalMoveToSleepInit(strategy);
}
DETIP_NATIVE(sub_8246E458, entityStrategyPinataAnimalIdNapInit);

// entityStrategyPinataAnimalIdNapCanDo(strategy): 1 for an animal that naps (its juice's runtime flag 0x8), unless it
// is normal or hungry and not tired; else 0.
float entityStrategyPinataAnimalIdNapCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kFlagNaps) == 0) {
    return 0.0f;
  }
  const uint32_t state = actor->_pinata.tagClass;
  if (state == 0 || state == 2) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    if (body != nullptr && BodyFlag(body, kBodyTired) == 0) {
      return 0.0f;
    }
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82473260, entityStrategyPinataAnimalIdNapCanDo);

// entityStrategyPinataAnimalIdNapRelease(strategy): the sub state and the body's napping flag cleared.
void entityStrategyPinataAnimalIdNapRelease(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  strategy->subState = 0;
  BodyFlag(body, kBodyNapping) = 0;
}
DETIP_NATIVE(sub_824732C0, entityStrategyPinataAnimalIdNapRelease);

// entityStrategyPinataAnimalIdNapTick(strategy): asleep, a perch that no longer holds makes the animal stand, fly up
// and land anywhere; an interruption disturbs it, a woken body or one out of the garden ends the nap, as does the nap
// timer running out. After waking it picks something else once its goals are done. Other sub states are the walk to
// sleep.
void entityStrategyPinataAnimalIdNapTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptNap);
  switch (strategy->subState) {
    case kSubStateStart:
      SetSubState(strategy, kSubStateSleeping);
      return;
    case kSubStateWait:
      return;
    case kSubStateSleeping:
      break;
    case kSubStateWoken:
    case kSubStateDisturbed:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      return;
    default:
      entityStrategyPinataAnimalMoveToSleepTick(strategy);
      return;
  }
  if (body->_state.id == kBodyStatePerched && entityStatePinataPerchCheckPerch(EntityPinataBodyOf(body)) == 0) {
    actor::actorMindGoalListClear(mind);
    AddTransitionGoal(mind, kTransitionStandQuick);
    GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 1;
    auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
    land->extra.runOnlyIfLastGoalFailed = 0;
    land->extra.canLandOnReluctantSurface = 0;
    land->extra._common.flyRegion = 3;
    land->extra.timeOutTimer = kLandSeconds;
    strategy->subState = kSubStateWoken;
    return;
  }
  if (interrupted != 0) {
    entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptDisturbed);
    SetSubState(strategy, kSubStateDisturbed);
    return;
  }
  if (BodyFlag(body, kBodyWokenUp) != 0) {
    SetSubState(strategy, kSubStateWoken);
    return;
  }
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    SetSubState(strategy, kSubStateDisturbed);
    return;
  }
  // The nap timer (idTimer) counts down while its bits are not all zero.
  if (std::bit_cast<uint32_t>(strategy->idTimer) != 0) {
    const float left = strategy->idTimer - actor->_timer.secs;
    strategy->idTimer = std::max(left, 0.0f);
  }
  if (strategy->idTimer > 0.0f) {
    return;
  }
  SetSubState(strategy, kSubStateWoken);
}
DETIP_NATIVE(sub_824732D8, entityStrategyPinataAnimalIdNapTick);

}  // namespace detip::native::entity

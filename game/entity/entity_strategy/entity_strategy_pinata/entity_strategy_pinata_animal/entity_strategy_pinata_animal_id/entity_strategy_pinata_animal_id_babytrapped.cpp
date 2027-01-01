// entity_strategy_pinata_animal_id_babytrapped, native: the BabyTrapped strategy: a baby animal that cannot get out is
// disappointed.

#include <bit>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateDisappointed = 40;
constexpr int32_t kSubStateCheer = 24;
constexpr uint32_t kBodyTrapped = 1094;  // body flag
constexpr uint32_t kHappyEventTrapped = 2;
constexpr uint32_t kHappyEventValue = 32000;

// The goals replaced by a transition and a wait until standing, in sub state subState.
void SetTransition(entityStrategyPinataAnimalInst_s* strategy, int32_t subState, const char* transition) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->subState = subState;
  actor::actorMindGoalListClear(mind);
  AddTransitionGoal(mind, transition);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

}  // namespace

// entityStrategyPinataAnimalIdBabyTrappedIntendToDo(strategy): 1 when the mind finds the animal trapped; else its
// body's +1094 flag is cleared and 0.
float entityStrategyPinataAnimalIdBabyTrappedIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (entityMindPinataAnimalTrappedForceCalculateIsTrapped(AnimalMind(actor)) != 0) {
    return 1.0f;
  }
  BodyFlag(body, kBodyTrapped) = 0;
  return 0.0f;
}
DETIP_NATIVE(sub_8243FF80, entityStrategyPinataAnimalIdBabyTrappedIntendToDo);

// entityStrategyPinataAnimalIdBabyTrappedInit(strategy): 5 seconds on the retry timer and the stats record's +2044
// wait on the happy meter timer; the goals replaced by the disappointed transition, then a wait until standing.
void entityStrategyPinataAnimalIdBabyTrappedInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_babyTrapped.retryTimer = 5.0f;
  strategy->_babyTrapped.happyMeterEventTimer = *stats::statsActorCommonGetTrappedWait(ActorStats(actor));
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = kSubStateDisappointed;
  actor::actorMindGoalListClear(mind);
  AddTransitionGoal(mind, kTransitionDisappoint);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_8243FFF0, entityStrategyPinataAnimalIdBabyTrappedInit);

// entityStrategyPinataAnimalIdBabyTrappedTick(strategy): a disappointed baby that is no longer trapped cheers (24)
// and then does something else. While trapped its happy meter timer runs down by the tick's step (unless its bits are
// 0): when it reaches 0 it starts again from the stats record's +2044 and the baby's happy meter gets event 2
// (32000); otherwise, once the goals are done, it is disappointed again.
void entityStrategyPinataAnimalIdBabyTrappedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t subState = strategy->subState;
  if (subState == kSubStateCheer) {
    if (GoalListEmpty(mind)) {
      DoSomething(strategy);
    }
    return;
  }
  if (subState != kSubStateDisappointed) {
    return;
  }
  if (BodyFlag(body, kBodyTrapped) == 0) {
    if (entityMindPinataAnimalTrappedForceCalculateIsTrapped(AnimalMind(actor)) == 0) {
      SetTransition(strategy, kSubStateCheer, kTransitionCheer);
      return;
    }
    BodyFlag(body, kBodyTrapped) = 1;
  }
  if (std::bit_cast<uint32_t>(strategy->_babyTrapped.happyMeterEventTimer) != 0) {
    const float left = strategy->_babyTrapped.happyMeterEventTimer - actor->_timer.secs;
    const float wait = -left >= 0.0f ? 0.0f : left;
    strategy->_babyTrapped.happyMeterEventTimer = wait;
    if (wait == 0.0f) {
      strategy->_babyTrapped.happyMeterEventTimer = *stats::statsActorCommonGetTrappedWait(ActorStats(actor));
      entityBodyPinataInst_s* pinataBody = &reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->pinataBody;
      entityBodyPinataAddHappyMeterEvent(pinataBody, &pinataBody->_happyMeter, kHappyEventTrapped, kHappyEventValue);
      return;
    }
  }
  if (!GoalListEmpty(mind)) {
    return;
  }
  SetTransition(strategy, kSubStateDisappointed, kTransitionDisappoint);
}
DETIP_NATIVE(sub_824400C0, entityStrategyPinataAnimalIdBabyTrappedTick);

}  // namespace detip::native::entity

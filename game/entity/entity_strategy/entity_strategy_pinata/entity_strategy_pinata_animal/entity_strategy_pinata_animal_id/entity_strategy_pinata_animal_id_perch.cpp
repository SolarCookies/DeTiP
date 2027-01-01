// entity_strategy_pinata_animal_id_perch, native: the Perch strategy: a bird rests on its perch for a while.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kSubStateGetFlying = 57;
constexpr int32_t kSubStatePerch = 107;
constexpr int32_t kSubStateDone = 134;

constexpr uint32_t kBodyTired = 1120;        // body flag
constexpr uint32_t kBodyWantsToPerch = 1045;  // body flag
constexpr uint32_t kBodyPerched = 1139;       // body flag

constexpr float kPerchMin = 30.0f;   // 0x820E74F4
constexpr float kPerchMax = 120.0f;  // 0x821613FC

// The bird takes off again: sub state 57 and a GetFlying goal that is not quick.
void TakeOff(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body) {
  strategy->subState = kSubStateGetFlying;
  actor::actorMindGoal_s* goal = AddGoal(ActorMind(body->actor), actor::actorMindGoalId_GetFlying);
  GoalAs<actor::actorMindGoal_GetFlying_s>(goal)->extra.getFlyingQuick = 0;
}

}  // namespace

// entityStrategyPinataAnimalIdPerchCanDo(strategy): 1 while the body wants to perch, else 0.
float entityStrategyPinataAnimalIdPerchCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return BodyFlag(Body(strategy), kBodyWantsToPerch) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82474AD8, entityStrategyPinataAnimalIdPerchCanDo);

// entityStrategyPinataAnimalIdPerchInit(strategy): a rested animal or a perched one waits 30 to 120 seconds on its
// perch (sub state 107); any other takes off first (57).
void entityStrategyPinataAnimalIdPerchInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t state = actor->_pinata.tagClass;
  actor::actorBodyInst_s* body = ActorBody(actor);
  bool perch = false;
  if ((state == 0 || state == 2) && body != nullptr && BodyFlag(body, kBodyTired) == 0) {
    perch = true;
  } else {
    // Retail reads +1139 of guest address 0 for an animal without a body; natively that animal does not perch.
    perch = body != nullptr && BodyFlag(body, kBodyPerched) != 0;
  }
  if (!perch) {
    TakeOff(strategy, body);
    return;
  }
  strategy->subState = kSubStatePerch;
  AddWaitGoal(ActorMind(body->actor), kPerchMin, kPerchMax);
}
DETIP_NATIVE(sub_82474B08, entityStrategyPinataAnimalIdPerchInit);

// entityStrategyPinataAnimalIdPerchTick(strategy): unless a path interrupt took over, the bird does something else
// once its goals are done in sub states 57 and 134; while perched it takes off when it no longer wants to perch, and
// again whenever its goals run out.
void entityStrategyPinataAnimalIdPerchTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (support::supportPinataStrategyHandlePathInterrupts(strategy) == 0) {
    return;
  }
  const int32_t subState = strategy->subState;
  if (subState == kSubStateGetFlying || subState == kSubStateDone) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
    return;
  }
  if (subState != kSubStatePerch) {
    return;
  }
  if (BodyFlag(body, kBodyWantsToPerch) == 0) {
    actor::actorMindGoalListClear(mind);
    TakeOff(strategy, body);
  }
  // As in retail, the goal list is tested again here: a bird whose list ran out gets a GetFlying goal.
  if (GoalListEmpty(mind)) {
    TakeOff(strategy, body);
  }
}
DETIP_NATIVE(sub_82474BC8, entityStrategyPinataAnimalIdPerchTick);

}  // namespace detip::native::entity

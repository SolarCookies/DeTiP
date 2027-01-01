// entity_strategy_pinata_animal_id_pointtoalert, native: the strategy where an animal points the player to something
// that needs attention.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyPointToAlert = 1179;
constexpr int32_t kStrategyAfterAlert = 1232;

constexpr int32_t kStateDone = 43;
constexpr int32_t kStatePoint = 112;

// The player activities (supportPinataMsg_Send_QueryPlayerActivity) that cut the pointing short.
constexpr int32_t kActivityBusyFirst = 3;
constexpr int32_t kActivityBusyLast = 4;

// entityStrategyPinataAnimalIdPointToAlert_meSetSubState(strategy, state) (stage 1 meSetSubState): pointing clears the
// goals, stands and plays the point to alert transition (the mind reached through the body).
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  actor::actorMindInst_s* mind = ActorMind(Body(strategy)->actor);
  strategy->subState = state;
  if (state != kStatePoint) {
    return;
  }
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionThenStand(mind, kTransitionPointToAlert);
}
DETIP_NATIVE(sub_824855F0, meSetSubState);

}  // namespace

// entityStrategyPinataAnimalIdPointToAlertCanDo(strategy): 1 when this strategy was requested (the main selector's
// priority strategy), else 0.
float entityStrategyPinataAnimalIdPointToAlertCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_selector.priorityNextStrategy == kStrategyPointToAlert ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82485510, entityStrategyPinataAnimalIdPointToAlertCanDo);

// entityStrategyPinataAnimalIdPointToAlertInit(strategy): pointing.
void entityStrategyPinataAnimalIdPointToAlertInit(entityStrategyPinataAnimalInst_s* strategy) {
  meSetSubState(strategy, kStatePoint);
}
DETIP_NATIVE(sub_82485538, entityStrategyPinataAnimalIdPointToAlertInit);

// entityStrategyPinataAnimalIdPointToAlertTick(strategy): a busy player stops the pointing; once the goals are done the
// animal requests strategy 1232 (the main selector's priority strategy) and is done, then picks something else once those goals are done too.
void entityStrategyPinataAnimalIdPointToAlertTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  const int32_t state = strategy->subState;
  if (state == kStateDone) {
    if (GoalListEmpty(mind)) {
      DoSomething(strategy);
    }
    return;
  }
  if (state != kStatePoint) {
    return;
  }
  const int32_t activity = support::supportPinataMsg_Send_QueryPlayerActivity();
  if (activity >= kActivityBusyFirst && activity <= kActivityBusyLast) {
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
  }
  if (GoalListEmpty(mind)) {
    strategy->_selector.priorityNextStrategy = kStrategyAfterAlert;
    strategy->subState = kStateDone;
  }
}
DETIP_NATIVE(sub_82485540, entityStrategyPinataAnimalIdPointToAlertTick);

}  // namespace detip::native::entity

// entity_strategy_pinata_animal_id_dedoscry, native: the DedosCry strategy: Dedos cries.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateCry = 68;
constexpr int32_t kSubStateDone = 43;

}  // namespace

// entityStrategyPinataAnimalIdDedosCryInit(strategy): the crying starts.
void entityStrategyPinataAnimalIdDedosCryInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdDedosCry_meSetSubState(strategy, kSubStateCry);
}
DETIP_NATIVE(sub_8244C310, entityStrategyPinataAnimalIdDedosCryInit);

// entityStrategyPinataAnimalIdDedosCryTick(strategy): each cry done starts another; once done (43) Dedos does
// something else.
void entityStrategyPinataAnimalIdDedosCryTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  if (subState == kSubStateDone) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
  } else if (subState == kSubStateCry) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataAnimalIdDedosCry_meSetSubState(strategy, kSubStateCry);
    }
  }
}
DETIP_NATIVE(sub_8244C318, entityStrategyPinataAnimalIdDedosCryTick);

// entityStrategyPinataAnimalIdDedosCry_meSetSubState(strategy, subState): whatever the sub state asked for, Dedos
// cries (68): a stand, the cry transition and a wait until standing.
void entityStrategyPinataAnimalIdDedosCry_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = kSubStateCry;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionGoal(mind, kTransitionCry);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_8244C360, entityStrategyPinataAnimalIdDedosCry_meSetSubState);

}  // namespace detip::native::entity

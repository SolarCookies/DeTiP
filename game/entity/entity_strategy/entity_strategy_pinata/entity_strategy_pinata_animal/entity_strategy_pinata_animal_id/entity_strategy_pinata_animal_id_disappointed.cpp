// entity_strategy_pinata_animal_id_disappointed, native: the Disappointed strategy: the animal shows its
// disappointment, then stands.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr int32_t kSubStateDisappointed = 40;
constexpr int32_t kSubStateDone = 160;
constexpr uint32_t kBodyFlagDisappointed = 1087;  // cleared as it starts

}  // namespace

// entityStrategyPinataAnimalIdDisappointed_meSetSubState(strategy, subState) (name proposed): 40 shows the
// disappointment (and waits until standing); 160 and 161 stand quickly.
void entityStrategyPinataAnimalIdDisappointed_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  const int32_t state = static_cast<int32_t>(subState);
  if (state == kSubStateDisappointed) {
    actor::actorMindGoalListClear(mind);
    AddTransitionGoal(mind, kTransitionDisappoint);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  } else if (state > 159 && state <= 161) {
    support::supportPinataActorStrategyStandQuick(strategy);
  }
}
DETIP_NATIVE(sub_8244DCE8, entityStrategyPinataAnimalIdDisappointed_meSetSubState);

// entityStrategyPinataAnimalIdDisappointedInit(strategy): the body's +1087 flag cleared; the disappointment starts.
void entityStrategyPinataAnimalIdDisappointedInit(entityStrategyPinataAnimalInst_s* strategy) {
  BodyFlag(Actor(strategy), kBodyFlagDisappointed) = 0;
  entityStrategyPinataAnimalIdDisappointed_meSetSubState(strategy, kSubStateDisappointed);
}
DETIP_NATIVE(sub_8244DDB8, entityStrategyPinataAnimalIdDisappointedInit);

// entityStrategyPinataAnimalIdDisappointedTick(strategy): after it the animal stands quickly, then does something
// else.
void entityStrategyPinataAnimalIdDisappointedTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  if (subState == kSubStateDisappointed) {
    if (GoalListEmpty(mind)) {
      strategy->subState = kSubStateDone;
      support::supportPinataActorStrategyStandQuick(strategy);
    }
  } else if (subState == kSubStateDone) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
  }
}
DETIP_NATIVE(sub_8244DDD0, entityStrategyPinataAnimalIdDisappointedTick);

}  // namespace detip::native::entity

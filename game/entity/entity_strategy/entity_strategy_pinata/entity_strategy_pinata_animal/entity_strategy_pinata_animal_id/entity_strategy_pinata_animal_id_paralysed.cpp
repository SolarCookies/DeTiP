// entity_strategy_pinata_animal_id_paralysed, native: the Paralysed strategy: a paralysed animal waits until it can
// move. The zero CanDo and IntendToDo most strategies share sit here too.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kSubStateParalysed = 119;
constexpr uint32_t kSubStateDone = 160;

}  // namespace

// entityStrategyPinataAnimalIdNever(strategy) (name proposed; the CanDo or IntendToDo of Null, BabyTrapped,
// ConjureAlert, DastardosKillPlantsInDedosGarden, DastardosTalkToRuffians, DastardosTrickSeedos, DedosCry, Hover,
// LookInGarden, Mine, Peek, PestRevertVariant, RuffianPoison, SellSomething and Walkthrough): always 0.
float entityStrategyPinataAnimalIdNever(entityStrategyPinataAnimalInst_s* strategy) {
  return 0.0f;
}
DETIP_NATIVE(sub_82473720, entityStrategyPinataAnimalIdNever);

// entityStrategyPinataAnimalIdParalysedInit(strategy): the paralysis starts (sub state 119).
void entityStrategyPinataAnimalIdParalysedInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdParalysed_meSetSubState(strategy, kSubStateParalysed);
}
DETIP_NATIVE(sub_82473730, entityStrategyPinataAnimalIdParalysedInit);

// entityStrategyPinataAnimalIdParalysedTick(strategy): once the paralysis is played out the goals are cleared (160);
// then the animal does something else.
void entityStrategyPinataAnimalIdParalysedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (subState == static_cast<int32_t>(kSubStateParalysed)) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    actor::actorMindInst_s* doneMind = MindThroughBody(Actor(strategy));
    strategy->subState = kSubStateDone;
    actor::actorMindGoalListClear(doneMind);
  } else if (subState == static_cast<int32_t>(kSubStateDone)) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_82473738, entityStrategyPinataAnimalIdParalysedTick);

// entityStrategyPinataAnimalIdParalysed_meSetSubState(strategy, subState): 119 plays the paralysed transition and
// waits until standing; 160 clears the goals.
void entityStrategyPinataAnimalIdParalysed_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateParalysed) {
    AddTransitionGoal(mind, kTransitionParalysed);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  } else if (subState == kSubStateDone) {
    actor::actorMindGoalListClear(mind);
  }
}
DETIP_NATIVE(sub_82473790, entityStrategyPinataAnimalIdParalysed_meSetSubState);

}  // namespace detip::native::entity

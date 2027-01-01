// entity_strategy_pinata_animal_id_performtrick, native: the PerformTrick strategy: an animal performs a trick it was
// asked for, learning it the first time.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr uint32_t kStrategyPerformTrick = 1148;

// The sub states.
constexpr uint32_t kSubStatePerform = 109;
constexpr uint32_t kSubStateStand = 134;
constexpr uint32_t kSubStateAfter = 151;

constexpr int32_t kCalloutTrickDone = 145;
constexpr int32_t kCalloutTrickStart = 146;

// Whether the trick being performed is one the animal has learnt.
bool TrickLearnt(const entityStrategyPinataAnimalInst_s* strategy, const entityBodyPinataAnimalTricks_s* tricks) {
  const int32_t trick = strategy->_performTrick.trick;
  if (trick == 1) {
    return tricks->primaryTrickLearnt == 1;
  }
  if (trick == 2) {
    return tricks->secondaryTrickLearnt == 1;
  }
  return false;
}

void CalloutExec(avatar::avatarInst_s* actor, int32_t callout) {
  avatar::avatarCalloutExec(&actor->_callout, callout, nullptr, nullptr, actor, actor);
}

}  // namespace

// entityStrategyPinataAnimalIdPerformTrickIntendToDo(strategy): 1 when the body has a trick to perform, else 0.
float entityStrategyPinataAnimalIdPerformTrickIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  return AnimalBody(strategy)->_tricks.requestedTrick != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82474C90, entityStrategyPinataAnimalIdPerformTrickIntendToDo);

// entityStrategyPinataAnimalIdPerformTrickInit(strategy): the trick asked of the body kept; sub state 134: the animal
// stands and waits until it is standing.
void entityStrategyPinataAnimalIdPerformTrickInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_performTrick.trick = AnimalBody(actor)->_tricks.requestedTrick;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = kSubStateStand;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_82474CC0, entityStrategyPinataAnimalIdPerformTrickInit);

// entityStrategyPinataAnimalIdPerformTrickTick(strategy): standing, the trick is performed; a learnt trick done or the
// wait after it over, the trick ends and the animal picks something else.
void entityStrategyPinataAnimalIdPerformTrickTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t subState = static_cast<uint32_t>(strategy->subState);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  const auto finish = [&] {
    AnimalBody(actor)->_tricks.learningWindowActive = 0;
    pinataactor::pinataactorNetSyncSendFlag154(actor, 0);
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  };
  if (subState == kSubStatePerform) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    if (TrickLearnt(strategy, &body->_tricks)) {
      finish();
      return;
    }
    entityStrategyPinataAnimalIdPerformTrick_meSetSubState(strategy, kSubStateAfter);
  } else if (subState == kSubStateStand) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataAnimalIdPerformTrick_meSetSubState(strategy, kSubStatePerform);
    }
  } else if (subState == kSubStateAfter) {
    if (GoalListEmpty(mind)) {
      finish();
    }
  }
}
DETIP_NATIVE(sub_82474D50, entityStrategyPinataAnimalIdPerformTrickTick);

// entityStrategyPinataAnimalIdPerformTrick_meSetSubState(strategy, subState): standing stands the animal; performing
// plays the trick (for one not learnt yet the learning window, its current trick updated off a client, a wait and the
// start callout first); after, a wait and the done callout.
void entityStrategyPinataAnimalIdPerformTrick_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  const auto* params = reinterpret_cast<const PerformTrickParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyPerformTrick));
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateAfter) {
    CalloutExec(actor, kCalloutTrickDone);
    AddWaitGoal(mind, params->afterWait, params->afterWait);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
    support::supportPinataAvatarNetSyncCalloutExec(actor, kCalloutTrickDone);
  } else if (subState == kSubStateStand) {
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  } else if (subState == kSubStatePerform) {
    entityBodyPinataAnimalTricks_s* tricks = &body->_tricks;
    if (!TrickLearnt(strategy, tricks)) {
      if (live::liveSessionInstIsClient(0) == 0 && tricks->currentTrick != tricks->requestedTrick) {
        tricks->currentTrick = tricks->requestedTrick;
      }
      tricks->learningWindowActive = 1;
      pinataactor::pinataactorNetSyncSendFlag154(actor, 1);
      AddWaitGoal(mind, params->performWait, params->performWait);
      CalloutExec(actor, kCalloutTrickStart);
      support::supportPinataAvatarNetSyncCalloutExec(actor, kCalloutTrickStart);
    }
    AddTransitionGoal(mind, kTransitionPerformTrick);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  }
}
DETIP_NATIVE(sub_82474E48, entityStrategyPinataAnimalIdPerformTrick_meSetSubState);

}  // namespace detip::native::entity

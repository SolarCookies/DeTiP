// entity_strategy_pinata_animal_id_produceready, native: the strategy where an animal that can make produce shows it
// is ready.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStateShow = 33;
constexpr uint32_t kMsgProduceReady = 567;  // told to the actor once the show is set up

// entityStrategyPinataAnimalIdProduceReady_meSetSubState(strategy) (stage 1 meSetSubState): whatever state is asked
// for, the show: the goals cleared, stand, play the produce ready transition, stand again; then the actor is told
// (message 567). The actor is reached through the body.
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Body(strategy)->actor;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = kStateShow;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionThenStand(mind, kTransitionProduceReady);
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgProduceReady);
  SendToAvatar(actor, &msg);
}
DETIP_NATIVE(sub_82485998, meSetSubState);

}  // namespace

// entityStrategyPinataAnimalIdProduceReadyCanDo(strategy): 1 when the actor is not producing (its body's
// special ability's canProduceNow clear, body +2872) and meets the produce requirements, else 0.
float entityStrategyPinataAnimalIdProduceReadyCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (AnimalBody(actor)->_specialAbility.canProduceNow == 0 && support::supportPinataSpecialAbilityCanProduceRequirementsCheck(actor, 0) != 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82485900, entityStrategyPinataAnimalIdProduceReadyCanDo);

// entityStrategyPinataAnimalIdProduceReadyInit(strategy): the show.
void entityStrategyPinataAnimalIdProduceReadyInit(entityStrategyPinataAnimalInst_s* strategy) {
  meSetSubState(strategy);
}
DETIP_NATIVE(sub_82485960, entityStrategyPinataAnimalIdProduceReadyInit);

// entityStrategyPinataAnimalIdProduceReadyTick(strategy): once the show's goals are done, pick something else.
void entityStrategyPinataAnimalIdProduceReadyTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != kStateShow) {
    return;
  }
  if (!GoalListEmpty(Mind(strategy))) {
    return;
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_82485968, entityStrategyPinataAnimalIdProduceReadyTick);

}  // namespace detip::native::entity

// entity_strategy_pinata_animal_id_dizzied, native: the Dizzied strategy: the animal is dizzy, then recovers.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"
#include "game/generator2/generator2.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateStand = 3;
constexpr uint32_t kSubStateDizzy = 24;
constexpr uint32_t kSubStateRecover = 160;
constexpr uint32_t kSubStateRecoverToo = 161;
constexpr int32_t kStrategyIdDizzyEnd = 1211;      // what a body with +1048 set does next
constexpr int32_t kStrategyIdInsideGarden = 1096;
constexpr uint32_t kBodyFlagDizzyEnd = 1048;
constexpr uint32_t kBodyFlagStayOut = 1053;
constexpr uint32_t kBodyFlagSentInside = 1133;

// The dizzy feeling's flag byte (feeling 0 of the feelings table at 0x82BD4B08, read through it by the original).
bool IsDizzy(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[kFeelingFlagByte0] != 0;
}

}  // namespace

// entityStrategyPinataAnimalIdDizzied_meSetSubState(strategy, subState): 3, 160 and 161 replace the goals with a quick
// stand; 24 plays the dizzied transition while the animal is dizzy, and stands it quickly (160) when it is not.
void entityStrategyPinataAnimalIdDizzied_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* bodyActor = ActorBody(Actor(strategy))->actor;
  actor::actorMindInst_s* mind = ActorMind(bodyActor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateDizzy) {
    float time = 0.0f;
    if (support::supportPinataMsg_Send_GetDizzy(bodyActor, &time) != 0) {
      AddTransitionGoal(mind, kTransitionDizzied);
      return;
    }
    strategy->subState = static_cast<int32_t>(kSubStateRecover);
    actor::actorMindInst_s* standMind = MindThroughBody(Actor(strategy));
    actor::actorMindGoalListClear(standMind);
    AddGoal(standMind, actor::actorMindGoalId_GetStandingQuick);
    return;
  }
  if (subState == kSubStateStand || subState == kSubStateRecover || subState == kSubStateRecoverToo) {
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  }
}
DETIP_NATIVE(sub_8244E278, entityStrategyPinataAnimalIdDizzied_meSetSubState);

// entityStrategyPinataAnimalIdDizziedInit(strategy): the strategy starts in sub state 3.
void entityStrategyPinataAnimalIdDizziedInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdDizzied_meSetSubState(strategy, kSubStateStand);
}
DETIP_NATIVE(sub_8244E5B8, entityStrategyPinataAnimalIdDizziedInit);

// entityStrategyPinataAnimalIdDizziedTick(strategy): 3 turns dizzy (24) once standing; 24 recovers (160) once the
// dizzy flag cleared; after recovering a body with +1048 set goes on to 1211, a pest that is not sour (and any animal
// whose body has +1053 set) picks something else, any other goes to the inside garden strategy (marking its body's
// +1133, and its kind no longer quick visits), picking something else when it cannot.
void entityStrategyPinataAnimalIdDizziedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateStand:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDizzied_meSetSubState(strategy, kSubStateDizzy);
      }
      return;
    case kSubStateDizzy:
      if (!IsDizzy(body)) {
        entityStrategyPinataAnimalIdDizzied_meSetSubState(strategy, kSubStateRecover);
      }
      return;
    case kSubStateRecover:
    case kSubStateRecoverToo: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlag(body, kBodyFlagDizzyEnd) != 0) {
        entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdDizzyEnd, &strategy->_selector);
        return;
      }
      if (BodyFlag(body, kBodyFlagStayOut) != 0 || (support::supportPinataTagIsPest(Tag(actor)) != 0 && support::supportPinataMsg_Send_IsPestSour(actor) == 0)) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      BodyFlag(body, kBodyFlagSentInside) = 1;
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdInsideGarden, &strategy->_selector) == 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      generator2::generator2GeneratorSetSpeciesCanDoQuickVisit(app::appSceneGetGenerator(actor->scene), Tag(actor), 0);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244E5C0, entityStrategyPinataAnimalIdDizziedTick);

}  // namespace detip::native::entity

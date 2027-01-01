// entity_strategy_pinata_animal_id_beingdirectedto, native: the BeingDirectedTo strategy: an animal the player directs
// walks where it is sent.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateStart = 151;
constexpr int32_t kSubStateWalking = 122;
constexpr int32_t kSubStateArrived = 160;
constexpr uint32_t kBodyDirected = 1068;  // body flag
constexpr uint32_t kBodyBusy = 1052;      // body flag
constexpr uint32_t kBodyMoving = 1061;    // body flag
constexpr float kShortRestShare = 0.25f;

// The goals replaced by a stand, then (when wait is set) a wait until standing.
void Stand(actor::actorMindInst_s* mind, bool wait) {
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  if (wait) {
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  }
}

}  // namespace

// entityStrategyPinataAnimalIdBeingDirectedToInit(strategy): the body's +1068 flag set; the goals replaced by a stand
// and a wait until standing.
void entityStrategyPinataAnimalIdBeingDirectedToInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  BodyFlag(actor, kBodyDirected) = 1;
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = kSubStateStart;
  Stand(mind, true);
}
DETIP_NATIVE(sub_82441250, entityStrategyPinataAnimalIdBeingDirectedToInit);

// entityStrategyPinataAnimalIdBeingDirectedTo_meSetSubState(strategy, subState): 151 replaces the goals with a stand
// and a wait until standing; 122 stands it and plays the rest transition, then waits the stats record's random pause
// (a quarter of it while the strategy has a parent, the strategy's rest time when one above 0 is asked for); 160
// stands it.
void entityStrategyPinataAnimalIdBeingDirectedTo_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = ActorBody(Actor(strategy))->actor;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  const int32_t state = static_cast<int32_t>(subState);
  if (state == kSubStateWalking) {
    float pauseMin = 0.0f;
    float pauseMax = 0.0f;
    stats::statsActorMovementGetRandomPause(ActorStats(actor), &pauseMin, &pauseMax);
    float shortest;
    float longest;
    if (strategy->_parent.currentParent != nullptr) {
      shortest = pauseMin * kShortRestShare;
      longest = pauseMax * kShortRestShare;
    } else {
      longest = pauseMax;
      shortest = pauseMin;
    }
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    AddTransitionGoal(mind, kTransitionRest);
    const float asked = strategy->restTimer;
    if (asked > 0.0f) {
      longest = asked;
      shortest = asked;
    }
    AddWaitGoal(mind, shortest, longest);
  } else if (state == kSubStateStart) {
    Stand(mind, true);
  } else if (state == kSubStateArrived) {
    Stand(mind, false);
  }
}
DETIP_NATIVE(sub_824413D8, entityStrategyPinataAnimalIdBeingDirectedTo_meSetSubState);

// entityStrategyPinataAnimalIdBeingDirectedToTick(strategy): once standing the walk starts (122); when it is done and
// the body is neither busy (+1052) nor moving (+1061) the animal stands (160); then it does something else.
void entityStrategyPinataAnimalIdBeingDirectedToTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (subState == kSubStateWalking) {
    if (BodyFlag(body, kBodyBusy) != 0 || BodyFlag(body, kBodyMoving) != 0 || !GoalListEmpty(mind)) {
      return;
    }
    actor::actorMindInst_s* walkMind = MindThroughBody(actor);
    strategy->subState = kSubStateArrived;
    Stand(walkMind, false);
  } else if (subState == kSubStateStart) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataAnimalIdBeingDirectedTo_meSetSubState(strategy, kSubStateWalking);
    }
  } else if (subState == kSubStateArrived) {
    if (GoalListEmpty(mind)) {
      DoSomething(strategy);
    }
  }
}
DETIP_NATIVE(sub_824412F0, entityStrategyPinataAnimalIdBeingDirectedToTick);

}  // namespace detip::native::entity

// entity_strategy_pinata_animal_id_dastardosgiveorderstoruffians, native: the DastardosGiveOrdersToRuffians strategy.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateWalk = 3;
constexpr uint32_t kSubStateClaw = 16;
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateLaugh = 111;
constexpr uint32_t kSubStateTalk = 137;
constexpr uint32_t kSubStateWait = 140;
constexpr uint32_t kSubStateArrived = 151;

constexpr float kFaceTolerance = 5.0f;  // 0x820E6E90

}  // namespace

// entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansCanDo(strategy): 1 while there are ruffians to order (the
// first node of the controller's +432 list) and orders are due (the workspace's +16), else 0.
float entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* dastardos = Dastardos(Actor(strategy));
  scene::sceneControl_s* controller = DastardosController(dastardos);
  const entityStrategyDastardosNode_s* ruffians = controller != nullptr ? scenecontrol::entitySceneControlPinataDastardosGetFirstFlowerInDedosGarden(controller) : nullptr;
  if (ruffians != nullptr && ruffians->avatar != nullptr && *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetOrdersDue(dastardos) != 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824480C0, entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansCanDo);

// entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansTick(strategy): Dastardos walks (3) until he arrives (151),
// which leads to the laugh (111); each of the claw (16), wait (140), talk (137) and laugh steps goes on to the next
// once the mind is done (wait, talk, arrived and done), and done (43) has the ai pick what he does next.
void entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateWalk: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
        entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(strategy, reached != 0 ? kSubStateArrived : kSubStateWalk);
      }
      return;
    }
    case kSubStateClaw:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(strategy, kSubStateWait);
      }
      return;
    case kSubStateWait:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(strategy, kSubStateTalk);
      }
      return;
    case kSubStateTalk:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(strategy, kSubStateArrived);
      }
      return;
    case kSubStateArrived:
      entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(strategy, kSubStateLaugh);
      return;
    case kSubStateLaugh:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(strategy, kSubStateDone);
      }
      return;
    case kSubStateDone:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82448120, entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansTick);

// entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(strategy, subState): the walk (3), the claw
// at the door (16), the turn to his target of 5 tolerance and a stand (140), the talk to the ruffians (137) and the
// laugh at Dedos' house (111). Retail quirk: the walk and the claw use a position of the original's frame that it
// never fills (whatever an earlier call left there); here it is the origin.
void entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  const ml::mlVec stalePos{};
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateWalk: {
      entityStrategyPinataAnimalMoveContext_s move;
      meMoveToPosition(WalkContext(&move, strategy), &stalePos);
      return;
    }
    case kSubStateClaw:
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &stalePos, 0);
      AddTransitionGoal(mind, kTransitionClawDoor);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    case kSubStateWait: {
      strategy->_now.target = nullptr;
      actor::actorMindGoal_s* turn = actorMindGoalAdd(mind, actor::actorMindGoalId_TurnToFaceTarget);
      actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
      GoalAs<actor::actorMindGoal_TurnToFaceTarget_s>(turn)->extra.tolerance = kFaceTolerance;
      return;
    }
    case kSubStateTalk:
      AddTransitionGoal(mind, kTransitionTalkToRuffians);
      return;
    case kSubStateLaugh:
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &strategy->_dastardosGiveOrdersToRuffians.posDedosHouse, 0);
      AddTransitionGoal(mind, kTransitionPointAndLaugh);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82448510, entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffians_meSetSubState);

}  // namespace detip::native::entity

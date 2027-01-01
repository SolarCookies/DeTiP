// entity_strategy_pinata_animal_id_dastardosremovepaintfromdoor, native: the DastardosRemovePaintFromDoor strategy:
// Dastardos claws the paint off his door.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateWalk = 3;
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateClaw = 66;
constexpr uint32_t kSubStateLeave = 105;
constexpr uint32_t kSubStatePath = 166;

// A climb around goal (20) in a direction (and the same after an escape), its stop times cleared.
void AddClimbAround(actor::actorMindInst_s* mind, int32_t direction) {
  auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  goal->extra.direction = direction;
  goal->extra.postEscapeDirection = direction;
  goal->extra.stopMaxTime = 0.0f;  // 0x8215C724
  goal->extra.stopMinTime = 0.0f;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorCanDo(strategy): always 0 (the tag test the original makes
// decides nothing).
float entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return 0.0f;
}
DETIP_NATIVE(sub_824497A0, entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorCanDo);

// entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorInit(strategy): the strategy starts in sub state 3.
void entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState(strategy, kSubStateWalk);
}
DETIP_NATIVE(sub_824497B8, entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorInit);

// entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorTick(strategy): the walk (3) goes on until it ends, then
// the path (166) (or the walk again when it failed); on the path, once within his size of the door he claws it (66);
// then the workspace's door flag is cleared and he leaves (105), stands (43) and lets the Dastardos ai pick his next
// deed.
void entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateWalk: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState(strategy, reached != 0 ? kSubStatePath : kSubStateWalk);
      return;
    }
    case kSubStatePath: {
      const float size = BodySize(ActorBody(actor));
      const float distanceSquared = avatar::avatarPosGetDistanceToPointSqr(actor, &strategy->_dastardosRemovePaintFromDoor.doorPosition);
      if (distanceSquared < size * size) {
        entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState(strategy, kSubStateClaw);
      }
      return;
    }
    case kSubStateClaw:
      if (GoalListEmpty(ActorMind(actor))) {
        *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetDoorFlag(workspace) = 0;
        entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState(strategy, kSubStateLeave);
      }
      return;
    case kSubStateLeave: {
      actor::actorMindInst_s* mind = ActorMind(actor);
      if (GoalListEmpty(mind)) {
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState(strategy, kSubStateDone);
      }
      return;
    }
    case kSubStateDone:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824497C0, entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorTick);

// entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState(strategy, subState): 3 walks (to a position
// of the original's frame it never sets: the strategy's CanDo is always 0, so this never runs; here the origin); 166
// sets the path and climbs; 66 turns to the door and claws it; 105 climbs away.
void entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateWalk: {
      // The move: urgency 1, decelerating, clipping allowed, no radius threshold, starting quickly, finishing when
      // stationary, to a safe destination, obeying the no fly period, starting from a run.
      const ml::mlVec stalePos{};
      entityStrategyPinataAnimalMoveContext_s move;
      meMoveToPosition(WalkContext(&move, strategy), &stalePos);
      return;
    }
    case kSubStatePath: {
      Ptr<ds::dsHandleUnit_s> handle = nullptr;
      support::supportPinataActorMindGoalAdd_SetPathTarget(ActorMind(actor), &handle);
      AddTransitionGoal(ActorMind(actor), kTransitionPath);
      AddClimbAround(ActorMind(actor), 0);
      return;
    }
    case kSubStateClaw:
      actor::actorMindGoalListClear(ActorMind(actor));
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(ActorMind(actor), &strategy->_dastardosRemovePaintFromDoor.doorPosition, 0);
      AddTransitionGoal(mind, kTransitionClawDoor);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    case kSubStateLeave:
      AddClimbAround(ActorMind(actor), 1);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82449BB8, entityStrategyPinataAnimalIdDastardosRemovePaintFromDoor_meSetSubState);

}  // namespace detip::native::entity

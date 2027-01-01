// entity_strategy_pinata_animal_id_dastardoswalkthroughobstacle, native: the DastardosWalkThroughObstacle strategy:
// Dastardos walks straight through what blocks his way.

#include <utility>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateWalk = 66;
constexpr uint32_t kSubStateStart = 90;
constexpr uint32_t kSubStateThrough = 105;
constexpr int32_t kStrategyIdCollectSickAnimal = 1070;
constexpr uint32_t kMoveDirect = 64;      // the move mask of a walk through obstacles
constexpr float kBlendSeconds = 2.0f;     // 0x820E6F80

using Workspace = scenecontrol::entitySceneControlPinataDastardosWorkspace_s;

// His anim timer reached the value it blends to (the transition ended).
bool AnimEnded(Workspace* workspace) {
  return *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetAnimTime(workspace) == *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetAnimEnd(workspace);
}

// The position of the A* node `index` of the scene's graph.
ml::mlVec AStarNode(app::appScene_s* scene, int32_t index) {
  const astar::aStarData_s* data = app::appSceneGetAStarData(scene);
  const auto* node = reinterpret_cast<const astar::aStarNodeData_s*>(static_cast<const uint8_t*>(data->nodes) + static_cast<int32_t>(data->nodeStride) * index);
  return node->position;
}

// supportPinataDastardosGetObstructionNodes with the actor's own A* affect lifted for the search. groundOnly is the
// stack argument the original passes past the footprint (1 for the first search, 0 for the second).
void GetObstructionNodes(app::appScene_s* scene, avatar::avatarInst_s* actor, const ml::mlVec* from, const ml::mlVec* to, int32_t* first, int32_t* last, int32_t* node, astar::aStarSurfaceTable_s* surfaces, float reach, uint32_t groundOnly) {
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const uint32_t affect = juice != nullptr ? juice->isAffectingAStar : 0u;
  pinataobj::pinataobjAffectAStar(actor, 0);
  support::supportPinataDastardosGetObstructionNodes(scene, from, to, first, last, node, 1, surfaces, reach, groundOnly);
  pinataobj::pinataobjAffectAStar(actor, affect);
}

// The anim timer blended to `target` over 2 seconds, unless it is there already.
void BlendAnimTimer(Workspace* workspace, float target) {
  const float time = *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetAnimTime(workspace);
  if (time == target) {
    return;
  }
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetAnimFrom(workspace) = time;
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetAnimElapsed(workspace) = 0.0f;  // 0x8215C724
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetAnimEnd(workspace) = target;
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetAnimSeconds(workspace) = kBlendSeconds;
}

// The mind of Dastardos as the controller has him. Retail quirk: without a controller the original reads guest
// address 160; here it is null.
actor::actorMindInst_s* DastardosMind(Workspace* workspace) {
  avatar::avatarInst_s* dastardos = DastardosActor(workspace);
  return dastardos != nullptr ? ActorMind(dastardos) : nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosWalkThroughObstacleInit(strategy): abilities 3, 4 and 17 off; the walk starts
// (sub state 90).
void entityStrategyPinataAnimalIdDastardosWalkThroughObstacleInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 17, 0);
  entityStrategyPinataAnimalIdDastardosWalkThroughObstacle_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_8244BA60, entityStrategyPinataAnimalIdDastardosWalkThroughObstacleInit);

// entityStrategyPinataAnimalIdDastardosWalkThroughObstacleRelease(strategy): abilities 3 and 4 back on, 17 off; the
// sub state cleared.
void entityStrategyPinataAnimalIdDastardosWalkThroughObstacleRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 17, 0);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8244BAD0, entityStrategyPinataAnimalIdDastardosWalkThroughObstacleRelease);

// entityStrategyPinataAnimalIdDastardosWalkThroughObstacleTick(strategy): Dastardos waits for his transition before he
// walks, walks through the obstacle and waits again before he is done, then his scene control picks what is next.
// While he walks with a grave to go to, a sick animal that can be collected swaps his two points and starts the
// collection (1070).
void entityStrategyPinataAnimalIdDastardosWalkThroughObstacleTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  Workspace* workspace = Dastardos(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateDone:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    case kSubStateWalk: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0 && reached != 0 && GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDastardosWalkThroughObstacle_meSetSubState(strategy, kSubStateThrough);
      }
      if (*scenecontrol::entitySceneControlPinataDastardosWorkspaceGetGrave(workspace) == nullptr || support::supportPinataHelperDastardosCanCollectSickAnimal(workspace) == 0) {
        return;
      }
      ml::mlVec* pointA = scenecontrol::entitySceneControlPinataDastardosWorkspaceGetPointA(workspace);
      ml::mlVec* pointB = scenecontrol::entitySceneControlPinataDastardosWorkspaceGetPointB(workspace);
      std::swap(*pointA, *pointB);
      // Retail quirk: without a controller the strategy is read from guest address 0 + 2408; here nothing is tried.
      avatar::avatarInst_s* dastardos = DastardosActor(workspace);
      if (dastardos != nullptr) {
        entityStrategyPinataAnimalInst_s* dastardosStrategy = ActorStrategy(dastardos);
        entityStrategyPinataSelectorTryToDo(dastardosStrategy, kStrategyIdCollectSickAnimal, &dastardosStrategy->_selector);
      }
      return;
    }
    case kSubStateStart:
      if (GoalListEmpty(mind) && AnimEnded(workspace)) {
        entityStrategyPinataAnimalIdDastardosWalkThroughObstacle_meSetSubState(strategy, kSubStateWalk);
      }
      return;
    case kSubStateThrough:
      if (GoalListEmpty(mind) && AnimEnded(workspace)) {
        strategy->subState = static_cast<int32_t>(kSubStateDone);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244BB40, entityStrategyPinataAnimalIdDastardosWalkThroughObstacleTick);

// entityStrategyPinataAnimalIdDastardosWalkThroughObstacle_meSetSubState(strategy, subState): the start (90) finds the
// obstruction between his first point and the controller's destination on the A* grid: its far node becomes the end
// (or, with a path past it or none at all, the node the obstruction leaves toward the destination; with no
// obstruction, the grave). He faces the end, his hits go off and his anim timer blends to a half. The walk (66) goes
// straight to the end; through (105) he stands, his hits come back and the timer blends to one.
void entityStrategyPinataAnimalIdDastardosWalkThroughObstacle_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  actor::actorMindInst_s* mind = ActorMind(actor);
  Workspace* workspace = Dastardos(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateWalk) {
    const ml::mlVec to = *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetPointB(workspace);
    const float reach = BodySize(ActorBody(actor)) * 0.5f;
    entityStrategyPinataAnimalMoveContext_s move;
    DefaultMoveContext(&move, strategy);
    move.moveMask = kMoveDirect;
    move.urgency = 1.0f;
    move.decel = 0;
    move.ignoreActorOccupancy = 1;
    move.radiusThreshold = reach;
    move.isWillingToCrossBoundaries = 1;
    move.ignoreObstructions = 1;
    move.makeDestinationSafe = 0;
    move.ignoreCloseEnoughCheck = 1;
    meMoveToPosition(&move, &to);
    return;
  }
  if (subState == kSubStateThrough) {
    AddTransitionGoal(mind, kTransitionStand);
    actor::actorMindInst_s* dastardosMind = DastardosMind(workspace);
    *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetHitsDisabled(workspace) = 0;
    support::supportPinataActorMindGoalAdd_SetHitsEnabledX(dastardosMind, 1);
    BlendAnimTimer(workspace, 1.0f);
    return;
  }
  if (subState != kSubStateStart) {
    return;
  }
  const float space = support::supportPinataActorGetStandSpaceForFreeSpace(actor);
  const astar::aStarDataPP_s* grid = reinterpret_cast<const astar::aStarDataPP_s*>(app::appSceneGetAStarData(scene));
  astar::aStarSurfaceTable_s* obstruction = &scene::scenePathObjectGetAStarInstance(actor->_pathObject.pathObject)->surfaces;
  const ml::mlVec* destination = scenecontrol::entitySceneControlPinataDastardosGetDestination(DastardosController(workspace));
  ml::mlVec from = *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetPointA(workspace);
  ml::mlVec to = *destination;
  int32_t nodeX = 0;
  int32_t nodeZ = 0;
  int32_t nodeLast = 0;
  astar::meGetClosestNodeToPositionOnLayer(&from, grid->nodeSize, grid->minBaseX, grid->minBaseZ, grid->numberOfNodesBaseX, grid->numberOfNodesBaseZ, &nodeX, &nodeZ);
  astar::meGetClosestNodeToPositionOnLayer(&to, grid->nodeSize, grid->minBaseX, grid->minBaseZ, grid->numberOfNodesBaseX, grid->numberOfNodesBaseZ, &nodeX, &nodeZ);
  // The first search, from the start to the destination: its first node in nodeZ, its last in nodeX.
  GetObstructionNodes(scene, actor, &from, &to, &nodeZ, &nodeLast, &nodeX, obstruction, space, 1);
  ml::mlVec end;
  bool searchFromDestination = false;
  if (nodeX == -1) {
    avatar::avatarPosGet(*scenecontrol::entitySceneControlPinataDastardosWorkspaceGetGrave(workspace), &to);
    end = to;
  } else {
    end = AStarNode(scene, nodeX);
    to = end;
    from = AStarNode(scene, nodeZ);
    // The original keeps the path in nodeLast's slot; nothing reads it.
    ds::dsList_s* path = nullptr;
    if (support::supportPinataAStarReachCanPathFromActorToPosition(&path, actor, &from, &to, 1) != 0) {
      searchFromDestination = true;
    } else {
      searchFromDestination = from.x == end.x && from.y == end.y && from.z == end.z;
    }
  }
  if (searchFromDestination) {
    // A way past the far node (or none at all): the obstruction searched again toward the destination, its first node
    // the end.
    const ml::mlVec at = *destination;
    GetObstructionNodes(scene, actor, &from, &at, &nodeX, &nodeLast, &nodeZ, nullptr, 0.0f, 0);
    if (nodeZ != -1) {
      end = AStarNode(scene, nodeZ);
      to = end;
    }
  }
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetPointA(workspace) = from;
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetPointB(workspace) = end;
  actor::actorMindGoalListClear(mind);
  mind->destinationPositionStack[mind->destinationPositionIndex] = end;
  AddTransitionGoal(mind, kTransitionStand);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &to, 0);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  actor::actorMindInst_s* dastardosMind = DastardosMind(workspace);
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetHitsDisabled(workspace) = 1;
  support::supportPinataActorMindGoalAdd_SetHitsEnabledX(dastardosMind, 0);
  BlendAnimTimer(workspace, 0.5f);
}
DETIP_NATIVE(sub_8244BDC8, entityStrategyPinataAnimalIdDastardosWalkThroughObstacle_meSetSubState);

}  // namespace detip::native::entity

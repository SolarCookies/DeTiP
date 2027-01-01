// support_pinata_helper_dastardos, native: Professor Pester's (Dastardos) path to a sick pinata: the path is planned
// around the obstacles in his way, walked, and he collects the animal once it is within his reach. The path lives in
// the garden's Dastardos workspace: its controller (dastardosControllerInst, his avatar and his settings) and the
// runtime after it (the sick animal, the crossing, the leg's point, the obstruction count and the path modes).

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/astar/astar.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_interrupt.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_misc.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_support.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace world;

namespace fpu = ml::fpu;

namespace {

using Workspace = entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s;

constexpr uint32_t kPlanFailed = 0;
constexpr uint32_t kPlanWalkReady = 2;
constexpr uint32_t kPlanCrossFirst = 3;
constexpr uint32_t kPlanToFront = 4;
constexpr uint32_t kPlanArrived = 5;
constexpr uint32_t kPlanThrough = 6;

// The strategies asked of him: collect the sick animal, walk through the obstacle and give up.
constexpr int32_t kDoCollectSick = 1070;
constexpr int32_t kDoWalkThrough = 1081;
constexpr int32_t kDoGiveUp = 1189;

// The interrupts that stop his move, and the move state the strategy is left in without a sick animal.
constexpr uint32_t kInterruptMove = 0x10000080;
constexpr int32_t kSubStateNoSick = 4;

// The pinata body flag set while he plans (+1160).
constexpr uint32_t kBodyPathing = 120;

constexpr float kMoveDefault = -1.0f;  // 0x820F5ABC, overwritten by the reach
constexpr float kNearReachScale = 1.5f;  // 0x820F5AA8
constexpr float kFarReachScale = 3.0f;   // 0x8212B3DC

// The connection masks of neighbours: 1 to 8 the straight ones, 16 to 128 the diagonals.
constexpr int32_t kStraightFirst = 1;
constexpr int32_t kStraightLast = 8;
constexpr int32_t kDiagonalFirst = 16;
constexpr int32_t kDiagonalLast = 128;

// The bytes a volume record's next offset walks by (the record's second byte) and the sphere type.
constexpr uint8_t kVolumeSphere = 0;

// A crossing candidate of the scouted line (60 bytes on the stack, copied whole as the original does): the scout's
// node, the blocked node beside it, their positions, and how many obstructions lie between each and the target.
struct Candidate_s {
  int32_t node;
  int32_t blocked;
  uint32_t unknown_08;
  ml::mlVec pos;
  ml::mlVec blockedPos;
  uint8_t unknown_24[12];
  int32_t obstructions;
  int32_t blockedObstructions;
  uint32_t unknown_38;
};

static_assert(sizeof(Candidate_s) == 60);

// Dastardos's controller and his avatar on the path, null without a controller.
entity::scenecontrol::entitySceneControlPinataDastardosInst_s* Controller(const Workspace* path) {
  return path->dastardosControllerInst;
}

avatar::avatarInst_s* PathAvatar(const Workspace* path) {
  const entity::scenecontrol::entitySceneControlPinataDastardosInst_s* const helper = Controller(path);
  return helper != nullptr ? helper->dastardosActor.get() : nullptr;
}

// The A* visibility flags: the debug override's when it is set, else 1.
uint32_t VisibilityMask() {
  const scene::sceneVisibilityAStarDebug_s* const debug = scene::sceneVisibilityAStarGetDebug();
  return debug->overridden != 0 ? debug->flags : 1u;
}

// The scene's A* graph of an avatar.
const astar::aStarDataPP_s* GraphOf(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const astar::aStarDataPP_s*>(avatar->scene->aStar.data.get());
}

// The position of graph node `node` (any index, as the original computes it).
const astar::aStarNodeData_s* GraphNode(const astar::aStarDataPP_s* graph, int32_t node) {
  return NodeOf(&graph->data, node);
}

// The first sick animal waiting to be collected (the helper's list at +0x1A4, the animal at +8 of its first node), null
// when there is none.
avatar::avatarInst_s* WaitingSick(const Workspace* path) {
  const ds::dsLinkedListNode_s* const first = Controller(path)->listSickAnimalsWaitingForCollection.nextPtr;
  if (first == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataDastardosSickAnimal_s*>(first)->actor;
}

// His A* footprint: the room his body needs to stand.
float Footprint(avatar::avatarInst_s* avatar) {
  return pinataactor::StandSpace(BodyOf(avatar));
}

// supportPinataDastardosGetObstructionNodes with his own A* footprint lifted while it searches (ground only, the table
// given).
void ObstructionNodes(avatar::avatarInst_s* avatar, const ml::mlVec* from, const ml::mlVec* to, int32_t* first, int32_t* last, int32_t* node, const astar::aStarSurfaceTable_s* table, float footprint) {
  const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(avatar);
  const uint32_t flags = juice != nullptr ? juice->isAffectingAStar : 0u;
  pinataobj::pinataobjAffectAStar(avatar, 0);
  supportPinataDastardosGetObstructionNodes(avatar->scene, from, to, first, last, node, 1, table, footprint, 1);
  pinataobj::pinataobjAffectAStar(avatar, flags);
}

// The path's mode set to plan again (1), the mode before kept.
void Replan(Workspace* path) {
  const int32_t before = path->runtime.pathMode;
  path->runtime.pathMode = static_cast<int32_t>(kDastardosPathModePlan);
  path->runtime.pathModePrev = before;
}

// His strategy asked to do `id` (its main selector).
uint32_t TryToDo(const Workspace* path, int32_t id) {
  auto* const strategy = reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(PathAvatar(path)));
  return static_cast<uint32_t>(entity::entityStrategyPinataSelectorTryToDo(strategy, id, &strategy->_selector));
}

// His reach scaled by his body and by `scale`.
float ScaledReach(avatar::avatarInst_s* avatar, float scale) {
  actor::actorBodyInst_s* const body = BodyOf(avatar);
  return body->actor->scale.z * body->radius * scale;
}

// The graph node's position.
ml::mlVec NodePoint(const astar::aStarDataPP_s* graph, int32_t node) {
  return GraphNode(graph, node)->position;
}

// A destination for his strategy picked near point within `far`.
uint32_t SelectNearPoint(avatar::avatarInst_s* avatar, float far, const ml::mlVec* point, ml::mlVec* result) {
  auto* const strategy = reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(avatar));
  return supportPinataActorStrategyDestinationSelectNearPoint(strategy, result, point, 0, 0, 1, 1, 0.0f, far);
}

// The node of the ground layer under a position (the column into x, the row into z).
int32_t GroundNode(const astar::aStarDataPP_s* graph, const ml::mlVec* pos, int32_t* x, int32_t* z) {
  const int32_t across = graph->numberOfNodesBaseX;
  astar::meGetClosestNodeToPositionOnLayer(pos, graph->nodeSize, graph->minBaseX, graph->minBaseZ, across, graph->numberOfNodesBaseZ, x, z);
  return across * *z + *x;
}

// The connection mask between two nodes.
uint32_t ConnectionMask(const astar::aStarDataPP_s* graph, int32_t a, int32_t b) {
  return astar::aStarDataPPGetConnectionMaskFromNodeIndices(&graph->data, a, b);
}

// Whether two nodes are straight neighbours: the mask is asked twice, as in the original.
bool StraightNeighbours(const astar::aStarDataPP_s* graph, int32_t a, int32_t b) {
  if (ConnectionMask(graph, a, b) == 0) {
    return false;
  }
  const int32_t mask = static_cast<int32_t>(ConnectionMask(graph, a, b));
  return mask >= kStraightFirst && mask <= kStraightLast;
}

// Whether a node blocks a footprint between from and node.
bool NodeBlocked(const astar::aStarDataPP_s* graph, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* table, float footprint) {
  return supportPinataAStarIsNodeBlocked(&graph->data, node, from, table, footprint) != 0;
}

// Whether a node is solid for the footprint: solid in the surface table, occupied, or (with a footprint) too small.
bool NodeSolid(const astar::aStarDataPP_s* graph, int32_t node, const astar::aStarSurfaceTable_s* table, float footprint) {
  if (astar::aStarDataIsSolid(&graph->data, node, table)) {
    return true;
  }
  const astar::aStarNodeData_s* const at = GraphNode(graph, node);
  if (IsOccupied(at)) {
    return true;
  }
  return IsTooSmall(at, footprint);
}

// A node list taken apart and freed.
void FreeList(astar::aStarNodeList_s* list) {
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
}

// The obstructions between a position and the target, counted on the scene's visibility A*.
int32_t CountObstructions(app::appScene_s* scene, const ml::mlVec* from, const ml::mlVec* to, const astar::aStarSurfaceTable_s* table) {
  return scene::sceneVisibilityAStarCountObstructions(scene, from, to, 1, 0, 0, 0, table);
}

// The path's crossing set: the node in front of the obstruction, then the node past it.
void SetCrossing(Workspace* path, const ml::mlVec& front, const ml::mlVec& back) {
  path->runtime.obstruction.posInFront = front;
  path->runtime.obstruction.posBehind = back;
}

}  // namespace

// meMoveAlongPath(path, strategy): with a sick animal to fetch, the strategy is asked to collect it once he can (or the
// doctor trigger is cleared when the doctor should be called); then the move ticks, and when it ends (or is
// interrupted) he plans again, or reaches the destination. On the last walk he plans again when fewer obstructions
// than the limit stand between him and the destination and the path is worth recalculating.
void meMoveAlongPath(Workspace* path, entity::entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t interrupted = entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMove);
  if (WaitingSick(path) != nullptr) {
    if (supportPinataHelperDastardosCanCollectSickAnimal(path) != 0) {
      TryToDo(path, kDoCollectSick);
      return;
    }
    if (entity::scenecontrol::entitySceneControlPinataDastardosNeedToTriggerDoctor(path) != 0) {
      path->runtime.sendDoctorAlert = 0;
    }
  }
  uint32_t moved = 0;
  const int32_t moving = entity::entityStrategyPinataAnimalMoveTickX(strategy, &moved);
  if (interrupted != 0 || moved == 0) {
    Replan(path);
  } else if (moving != 0) {
    meOnReachedPathDestination(path);
  }
  if (path->runtime.pathMode != static_cast<int32_t>(kDastardosPathModeLastWalk)) {
    return;
  }
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  const ml::mlVec destination = Controller(path)->pathDestination;
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  const int32_t obstructions = CountObstructions(avatar->scene, &position, &destination, nullptr);
  if (obstructions < path->runtime.numObstructions && meShouldRecalculatePath(path) != 0) {
    Replan(path);
  }
}
DETIP_NATIVE(sub_8257AD70, meMoveAlongPath);

// meOnReachedPathDestination(path): at the end of a walk: after the first (2), with a sick animal to fetch, the
// strategy is asked to collect it when it stands at the destination, else the destination moves to where it is and he
// plans again (without one, his strategy's sub state becomes 4); after the middle walk (3) he walks through the
// obstacle when he should at once, else plans again; after the last (4) he plans again.
void meOnReachedPathDestination(Workspace* path) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  const int32_t mode = path->runtime.pathMode;
  if (mode == static_cast<int32_t>(kDastardosPathModeLastWalk)) {
    path->runtime.pathModePrev = mode;
    path->runtime.pathMode = static_cast<int32_t>(kDastardosPathModePlan);
    return;
  }
  if (mode == static_cast<int32_t>(kDastardosPathModeMiddleWalk)) {
    if (meShouldWalkThroughObstacleImmediately(path, avatar) != 0) {
      TryToDo(path, kDoWalkThrough);
      return;
    }
    Replan(path);
    return;
  }
  if (mode != static_cast<int32_t>(kDastardosPathModeFirstWalk)) {
    return;
  }
  avatar::avatarInst_s* const sick = WaitingSick(path);
  if (sick == nullptr) {
    reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(avatar))->subState = kSubStateNoSick;
    return;
  }
  ml::mlVec at;
  avatar::avatarPosGet(sick, &at);
  const ml::mlVec place = at;
  entity::scenecontrol::entitySceneControlPinataDastardosInst_s* const helper = Controller(path);
  at = helper->pathDestination;
  if (place.x == at.x && place.y == at.y && place.z == at.z) {
    TryToDo(path, kDoCollectSick);
    return;
  }
  MindOf(PathAvatar(path))->destinationPositionIndex = 0;
  helper->pathDestination = place;
  Replan(path);
}
DETIP_NATIVE(sub_8257AF10, meOnReachedPathDestination);

// meShouldRecalculatePath(path): whether the node past the first obstruction between him and the destination is
// nearer the destination than the path's point is (squared distances); 0 without an obstruction.
uint32_t meShouldRecalculatePath(Workspace* path) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  const ml::mlVec destination = Controller(path)->pathDestination;
  const astar::aStarDataPP_s* const graph = GraphOf(avatar);
  int32_t node = 0;
  int32_t first = 0;
  int32_t last = 0;
  ObstructionNodes(avatar, &position, &destination, &node, &first, &last, nullptr, Footprint(avatar));
  if (node == -1) {
    return 0;
  }
  const ml::mlVec& nodeAt = GraphNode(graph, node)->position;
  const ml::mlVec& point = path->runtime.destinationPos;
  const float toPoint = DistanceSq(destination, point);
  const float toNode = DistanceSq(destination, nodeAt);
  return toPoint > toNode ? 1u : 0u;
}
DETIP_NATIVE(sub_8257B688, meShouldRecalculatePath);

// meShouldWalkThroughObstacleImmediately(path, avatar): whether the first obstruction between him and the destination
// starts at the node he stands on, or that node has an A* connection to it. The search uses his own path search's
// surface table.
uint32_t meShouldWalkThroughObstacleImmediately(Workspace* path, avatar::avatarInst_s* avatar) {
  const astar::aStarSurfaceTable_s* const table = &avatar->_pathObject.pathObject->aStarInstance->surfaces;
  const astar::aStarDataPP_s* const graph = GraphOf(avatar);
  const float footprint = Footprint(avatar);
  const ml::mlVec destination = Controller(path)->pathDestination;
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  int32_t x = 0;
  int32_t z = 0;
  int32_t last = 0;
  const int32_t standing = GroundNode(graph, &position, &x, &z);
  ObstructionNodes(avatar, &position, &destination, &z, &last, &x, table, footprint);
  const int32_t first = z;
  if (first == standing) {
    return 1;
  }
  return ConnectionMask(graph, first, standing) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8257BD30, meShouldWalkThroughObstacleImmediately);

// meGetPathToNodeInFrontOfFirstObstruction(reach, path, from, node): a destination picked near the node (within 1.5
// of his scaled reach, else 3), and whether he can walk there: 3 when the A* reach finds a path, else 0; 0 when no
// destination was found.
uint32_t meGetPathToNodeInFrontOfFirstObstruction(ds::dsList_s** reach, Workspace* path, const ml::mlVec* from, int32_t node) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  ml::mlVec result{};
  const ml::mlVec point = NodePoint(GraphOf(avatar), node);
  if (SelectNearPoint(avatar, ScaledReach(avatar, kNearReachScale), &point, &result) == 0) {
    const uint32_t second = SelectNearPoint(avatar, ScaledReach(avatar, kFarReachScale), &point, &result);
    if (second == 0) {
      return second;
    }
  }
  return supportPinataAStarReachCanPathFromActorToPosition(reach, avatar, from, &result, 1) != 0 ? kPlanCrossFirst : 0u;
}
DETIP_NATIVE(sub_8257B458, meGetPathToNodeInFrontOfFirstObstruction);

// meGetPathToNodeOnOtherSideOfFirstObstruction(reach, path, from, to): the first obstruction between from and to
// found with his own A* footprint lifted, a destination picked near the node past it (within 3 times his scaled
// reach), and the A* reach's answer for walking there; 0 when there is no such node or destination.
uint32_t meGetPathToNodeOnOtherSideOfFirstObstruction(ds::dsList_s** reach, Workspace* path, const ml::mlVec* from, const ml::mlVec* to) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  int32_t node = 0;
  int32_t first = 0;
  int32_t last = 0;
  ObstructionNodes(avatar, from, to, &first, &last, &node, nullptr, Footprint(avatar));
  if (node == -1) {
    return 0;
  }
  ml::mlVec result{};
  const ml::mlVec point = NodePoint(GraphOf(avatar), node);
  if (SelectNearPoint(avatar, ScaledReach(avatar, kFarReachScale), &point, &result) == 0) {
    return 0;
  }
  return supportPinataAStarReachCanPathFromActorToPosition(reach, avatar, from, &result, 1);
}
DETIP_NATIVE(sub_8257B288, meGetPathToNodeOnOtherSideOfFirstObstruction);

// supportPinataHelperDastardosPathTick(path, strategy): idle (0) starts planning; planning (1) heads for the helper's
// destination: the mind's goals cleared, the path generated and its result made the mode (unless it failed or he is
// there); walking (2 to 4) moves him along the path.
void supportPinataHelperDastardosPathTick(Workspace* path, entity::entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  switch (static_cast<uint32_t>(path->runtime.pathMode)) {
    case kDastardosPathModeIdle:
      path->runtime.pathMode = static_cast<int32_t>(kDastardosPathModePlan);
      path->runtime.pathModePrev = 0;
      break;
    case kDastardosPathModePlan: {
      const ml::mlVec destination = Controller(path)->pathDestination;
      path->runtime.destinationPos = {};
      actor::actorMindGoalListClear(MindOf(avatar));
      BodyFlag(BodyOf(avatar), kBodyPathing) = 1;
      const uint32_t result = supportPinataHelperDastardosGeneratePathToPoint(path, avatar, &destination);
      if (result != kPlanFailed && result != kPlanArrived) {
        supportPinataHelperDastardosSetPathMode(path, static_cast<int32_t>(result));
      }
      break;
    }
    case kDastardosPathModeFirstWalk:
    case kDastardosPathModeMiddleWalk:
    case kDastardosPathModeLastWalk:
      meMoveAlongPath(path, strategy);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8257A690, supportPinataHelperDastardosPathTick);

// supportPinataHelperDastardosSetPathMode(path, mode): the mode set (the old one kept); a walking mode (2 to 4) sends
// him toward the path's point within half his reach (his scale, model scale and cylinder radius), and 6 plans again
// (mode 1).
void supportPinataHelperDastardosSetPathMode(Workspace* path, int32_t mode) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  const int32_t before = path->runtime.pathMode;
  auto* const strategy = reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(avatar));
  path->runtime.pathMode = mode;
  path->runtime.pathModePrev = before;
  if (mode < static_cast<int32_t>(kDastardosPathModeFirstWalk)) {
    return;
  }
  if (mode > static_cast<int32_t>(kDastardosPathModeLastWalk)) {
    if (mode == static_cast<int32_t>(kDastardosPathModeReplan)) {
      supportPinataHelperDastardosSetPathMode(path, static_cast<int32_t>(kDastardosPathModePlan));
    }
    return;
  }
  entity::entityStrategyPinataAnimalMoveContext_s request;
  request.ignoreCloseEnoughCheck = 0;
  request.animalStrategy = strategy;
  request.isPlayerDirected = 0;
  request.ignoreObstructions = 0;
  request.useFrontPosition = 0;
  request.allowClipping = 1;
  request.finishWhenStationary = 1;
  request.makeDestinationSafe = 1;
  request.radiusThreshold = kMoveDefault;
  request.selectPointGrabFlags = 1;
  request.urgency = 1.0f;
  request.moveCloseWhenFail = 0;
  request.failIfCantMatchTargetMoveMode = 0;
  request.obeyNoFlyPeriod = 1;
  request.startFromRun = 1;
  request.forceGardenRegion = 0;
  request.moveMask = 1;
  request.isWillingToCrossBoundaries = 1;
  ml::mlVec point = path->runtime.destinationPos;
  request.startMovingQuickly = 0;
  request.decel = 0;
  request.ignoreActorOccupancy = 1;
  const float reach = avatar->_model.scale.z * avatar->_extent.animatedCylinder.radius * avatar->scale.z;
  request.ignoreCloseEnoughCheck = 1;
  request.radiusThreshold = std::fabs(reach) * 0.5f;
  entity::meMoveToPosition(&request, &point);
}
DETIP_NATIVE(sub_8257A7A0, supportPinataHelperDastardosSetPathMode);

// supportPinataHelperDastardosCanCollectSickAnimal(path): whether he can collect the sick animal now: it is within
// his reach and either in sight of the destination or the path allows it anyway.
uint32_t supportPinataHelperDastardosCanCollectSickAnimal(Workspace* path) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  ml::mlVec here;
  avatar::avatarPosGet(avatar, &here);
  if (meIsDastardosWithinHittingRangeOfSickAnimal(path, avatar) == 0) {
    return 0;
  }
  app::appScene_s* const scene = avatar->scene;
  const ml::mlVec destination = Controller(path)->pathDestination;
  const uint32_t mask = VisibilityMask();
  if (scene::_sceneVisibilityAStarPPCheck(scene, &here, &destination, mask, nullptr, nullptr, 0, nullptr) != 0) {
    return 1;
  }
  return path->runtime.canCollectWhilstInObstacle != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8257A8D8, supportPinataHelperDastardosCanCollectSickAnimal);

// meIsDastardosWithinHittingRangeOfSickAnimal(path, avatar): whether the sick animal is within his stick's reach on
// the ground plane, or, when it is within three reaches, whether any of its bounding spheres comes within his reach
// plus the sphere's radius. A model with
// no volume list (the original reads guest address 8) counts as out of reach.
uint32_t meIsDastardosWithinHittingRangeOfSickAnimal(Workspace* path, avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* const sick = path->runtime.currentSickAnimal;
  ml::mlVec mine;
  ml::mlVec theirs;
  avatar::avatarPosGet(avatar, &mine);
  avatar::avatarPosGet(sick, &theirs);
  const float reach = Controller(path)->stickHittingRange;
  const float closeEnough = reach * kFarReachScale;
  const float reachSquared = reach * reach;
  const float squared = DistanceSqXZ(theirs, mine);
  if (squared < reachSquared) {
    return 1;
  }
  if (!(squared < closeEnough * closeEnough)) {
    return 0;
  }
  const db::dbModelVolumeList_s* const list = sick->_model.model->runtime->unit4;
  if (list == nullptr) {
    return 0;
  }
  const uint8_t* primitive = reinterpret_cast<const uint8_t*>(db::dbModelVolumeListGetFirst(list));
  while (true) {
    const auto* const record = reinterpret_cast<const db::dbModelVolume_s*>(primitive);
    if (record->type == kVolumeSphere) {
      const anim::animPose_s* const pose = avatar::avatarModelGetPose(sick);
      ml::mlVec centre;
      const float radius = db::meSphereTransform(record, &sick->_mtx.basis, pose, &centre);
      if (DistanceSq(centre, mine) < reachSquared + radius * radius) {
        return 1;
      }
    }
    const uint32_t next = record->size;
    if (next == 0) {
      return 0;
    }
    primitive += next;
  }
}
DETIP_NATIVE(sub_8257B140, meIsDastardosWithinHittingRangeOfSickAnimal);

// meGetNodeAtBestPlaceToCrossObstruction(path, from, to, lastClear, out): when the two points cannot see each other,
// the accessible node with the fewest obstructions between them (up to his A* search depth), stored out; whether there
// was one. The visibility check leaves the last clear point in lastClear.
uint32_t meGetNodeAtBestPlaceToCrossObstruction(Workspace* path, const ml::mlVec* from, const ml::mlVec* to, ml::mlVec* lastClear, int32_t* out) {
  app::appScene_s* const scene = PathAvatar(path)->scene;
  const astar::aStarData_s* const astar = scene->aStar.data;
  int32_t closest = 0;
  astar::aStarDataPPGetClosestNodeToPosition(astar, from, &closest);
  astar::aStarDataPPGetClosestNodeToPosition(astar, to, &closest);
  if (scene::_sceneVisibilityAStarPPCheck(scene, from, to, VisibilityMask(), nullptr, lastClear, 0, nullptr) != 0) {
    return 0;
  }
  const int32_t node = supportPinataHelperDastardosFindAccessibleNodeWithLeastNumObstructionsX(path, from, to, static_cast<uint32_t>(Controller(path)->aStarSearchDepth));
  *out = node;
  return node != -1 ? 1u : 0u;
}
DETIP_NATIVE(sub_8257B5A0, meGetNodeAtBestPlaceToCrossObstruction);

// supportPinataHelperDastardosGeneratePathToPoint(path, avatar, destination): the next leg toward the destination.
// With a sick animal he can collect, the strategy is asked to collect it (5). Standing on the destination's node ends
// the first walk at once. Otherwise, with his own A* footprint and the sick animal's lifted while it looks: a direct
// path makes a walk (2); none and nothing in the way gives up (0, strategy 1189, the footprints left lifted as in the
// original); else the node past the first obstruction (4 when its path is short enough, its point at the first cycle),
// the best place to cross (6 and a walk through when he already stands there, else 3 toward the node in front of it).
// A plan of 0 that cannot see the destination walks through (6). The leg's point is stored in the runtime.
uint32_t supportPinataHelperDastardosGeneratePathToPoint(Workspace* path, avatar::avatarInst_s* avatar, const ml::mlVec* destination) {
  uint32_t plan = kPlanFailed;
  app::appScene_s* const scene = avatar->scene;
  const astar::aStarDataPP_s* const graph = GraphOf(avatar);
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  int32_t x = 0;
  int32_t startZ = 0;
  int32_t endZ = 0;
  const int32_t start = GroundNode(graph, &position, &x, &startZ);
  const int32_t end = GroundNode(graph, destination, &x, &endZ);
  if (path->runtime.currentSickAnimal != nullptr && supportPinataHelperDastardosCanCollectSickAnimal(path) != 0) {
    TryToDo(path, kDoCollectSick);
    return kPlanArrived;
  }
  if (start == end) {
    const int32_t before = path->runtime.pathMode;
    path->runtime.pathMode = static_cast<int32_t>(kDastardosPathModeFirstWalk);
    path->runtime.pathModePrev = before;
    meOnReachedPathDestination(path);
  }
  avatar::avatarInst_s* const sick = path->runtime.currentSickAnimal;
  pinataobj::pinataobjAffectAStar(avatar, 0);
  if (sick != nullptr) {
    pinataobj::pinataobjAffectAStar(sick, 0);
  }
  ml::mlVec target = *destination;
  path->runtime.numObstructions = CountObstructions(scene, &position, &target, nullptr);
  supportPinataHelperRestrictMovementToGarden(avatar);
  path->runtime.destinationPos = {};
  ds::dsList_s* reach = nullptr;
  bool storePoint = false;
  if (supportPinataAStarReachCanPathFromActorToPosition(&reach, avatar, &position, &target, 0) != 0) {
    plan = kPlanWalkReady;
    storePoint = true;
  } else {
    if (path->runtime.numObstructions == 0) {
      TryToDo(path, kDoGiveUp);
      return kPlanFailed;
    }
    bool crossed = false;
    if (meGetPathToNodeOnOtherSideOfFirstObstruction(&reach, path, &position, &target) != 0) {
      const ds::dsList_s* const aStarPath = reach;
      // Retail quirk: the helper is read without a null check.
      const int32_t cycles = fpu::ConvertToInt32TowardZero(static_cast<double>(Controller(path)->maxLengthOfPathSegment));
      if (static_cast<int32_t>(aStarPath->listSize) < cycles) {
        astar::aStarPathGetPosAtCycle(aStarPath, 1.0f, &target);
        plan = kPlanToFront;
        storePoint = true;
        crossed = true;
      }
      if (!crossed) {
        plan = kPlanFailed;
      }
    }
    ml::mlVec standing{};
    int32_t best = 0;
    if (!crossed && meGetNodeAtBestPlaceToCrossObstruction(path, &position, destination, &standing, &best) != 0) {
      int32_t standingNode = 0;
      avatar::avatarPosGet(avatar, &standing);
      astar::aStarDataPPGetClosestNodeToPosition(&graph->data, &standing, &standingNode);
      if (best == standingNode) {
        TryToDo(path, kDoWalkThrough);
        plan = kPlanThrough;
      } else {
        plan = meGetPathToNodeInFrontOfFirstObstruction(&reach, path, &position, best);
        if (plan == kPlanCrossFirst) {
          astar::aStarPathGetPosAtCycle(reach, 1.0f, &target);
          storePoint = true;
        }
      }
    }
  }
  if (storePoint) {
    path->runtime.destinationPos = target;
  }
  if (sick != nullptr) {
    pinataobj::pinataobjAffectAStar(sick, 1);
  }
  pinataobj::pinataobjAffectAStar(avatar, 1);
  if (plan == kPlanFailed) {
    if (scene::_sceneVisibilityAStarPPCheck(avatar->scene, &position, destination, VisibilityMask(), nullptr, nullptr, 0, nullptr) == 0) {
      TryToDo(path, kDoWalkThrough);
      plan = kPlanThrough;
    }
  }
  return plan;
}
DETIP_NATIVE(sub_82579C68, supportPinataHelperDastardosGeneratePathToPoint);

// supportPinataHelperDastardosFindAccessibleNodeWithLeastNumObstructionsX(path, from, to, maxObstructions): where he
// should cross between from and to. The obstruction on the line between them (with his footprint lifted) gives a node
// in front and one past it, made straight neighbours when they are not. A blocked trace along the obstruction from
// there (the footprint lifted again) offers pairs of a reachable node and the blocked node beside it: the first pair
// one obstruction from the target wins, else the pair with the fewest obstructions from its reachable node, skipping
// nodes the blockage itself holds. Without a trace the closest nodes to the two crossing points are used, without a
// pair the line's own nodes. The crossing is stored in the runtime. Returns the node to cross at.
int32_t supportPinataHelperDastardosFindAccessibleNodeWithLeastNumObstructionsX(Workspace* path, const ml::mlVec* from, const ml::mlVec* to, uint32_t maxObstructions) {
  avatar::avatarInst_s* const avatar = PathAvatar(path);
  app::appScene_s* const scene = avatar->scene;
  const astar::aStarInst_s* const traceData = avatar->_pathObject.pathObject->aStarInstance;
  const astar::aStarDataPP_s* const graph = GraphOf(avatar);
  astar::aStarNodeList_s* scoutList = nullptr;
  astar::aStarNodeList_s* blockageList = nullptr;
  int32_t frontNode = -1;
  int32_t frontLocal = frontNode;
  int32_t backLocal = 0;
  int32_t front = 0;
  int32_t past = 0;
  ml::mlVec backPos{};
  ml::mlVec frontPos{};
  const float footprint = Footprint(avatar);
  ObstructionNodes(avatar, from, to, &front, &backLocal, &past, nullptr, footprint);
  int32_t backNode = backLocal;
  if (backNode == -1) {
    backNode = past;
  }
  backLocal = backNode;
  backPos = NodePoint(graph, backNode);
  if (front != -1) {
    frontNode = front;
    frontLocal = frontNode;
    frontPos = NodePoint(graph, frontNode);
  }
  if (!StraightNeighbours(graph, frontNode, backNode)) {
    const ml::mlVec back = NodePoint(graph, backNode);
    const ml::mlVec frontAt = NodePoint(graph, frontNode);
    const int32_t crossing = frontNode;
    if (supportPinataHelperDastardosMakeNodesEitherSideOfObstacleAdjacent(const_cast<astar::aStarData_s*>(&graph->data), scene, nullptr, footprint, &frontPos, &backPos, &frontLocal, &backLocal) == 0) {
      SetCrossing(path, frontAt, back);
      return crossing;
    }
    frontNode = frontLocal;
    backNode = backLocal;
  }
  pinataobj::pinataobjAffectAStar(avatar, 0);
  const uint32_t traced = supportPinataAStarTraceBlocked(const_cast<astar::aStarData_s*>(&graph->data), &scoutList, &blockageList, traceData, &frontPos, &backPos, maxObstructions, 0.0f);
  pinataobj::pinataobjAffectAStar(avatar, 1);
  if (traced == 0) {
    astar::aStarDataPPGetClosestNodeToPosition(&graph->data, &frontPos, &front);
    astar::aStarDataPPGetClosestNodeToPosition(&graph->data, &backPos, &past);
    if (scoutList != nullptr) {
      FreeList(scoutList);
    }
    if (blockageList != nullptr) {
      FreeList(blockageList);
    }
    SetCrossing(path, frontPos, backPos);
    return front;
  }
  astar::aStarNodeList_s* const scout = scoutList;
  astar::aStarNodeList_s* const blockage = blockageList;
  Candidate_s best{};
  Candidate_s candidate{};
  int32_t bestNode = -1;
  int32_t bestObstructions = 0;
  best.node = bestNode;
  best.obstructions = 0;
  const int32_t count = static_cast<int32_t>(scout->nodeList.listSize);
  for (int32_t i = 0; i < count; ++i) {
    const int32_t node = ListNode(scout, i);
    const int32_t blocked = ListNode(blockage, i);
    candidate.node = node;
    candidate.blocked = blocked;
    candidate.pos = NodePoint(graph, node);
    candidate.blockedPos = NodePoint(graph, blocked);
    if (!StraightNeighbours(graph, node, blocked)) {
      continue;
    }
    const int32_t obstructions = CountObstructions(scene, &candidate.pos, to, nullptr);
    candidate.obstructions = obstructions;
    candidate.blockedObstructions = CountObstructions(scene, &candidate.blockedPos, to, nullptr);
    bool held = false;
    const int32_t blockedCount = static_cast<int32_t>(blockage->nodeList.listSize);
    for (int32_t k = 0; k < blockedCount; ++k) {
      if (node == ListNode(blockage, k)) {
        held = true;
        break;
      }
    }
    if (held) {
      continue;
    }
    if (bestNode == -1 || obstructions < bestObstructions) {
      std::memcpy(&best, &candidate, sizeof(Candidate_s));
      bestNode = best.node;
    }
    bestObstructions = best.obstructions;
    if (bestObstructions == 1) {
      FreeList(scout);
      FreeList(blockage);
      SetCrossing(path, best.pos, best.blockedPos);
      return bestNode;
    }
  }
  if (bestNode != -1) {
    SetCrossing(path, best.pos, best.blockedPos);
  } else {
    bestNode = frontNode;
    SetCrossing(path, NodePoint(graph, frontNode), NodePoint(graph, backNode));
  }
  FreeList(scout);
  FreeList(blockage);
  return bestNode;
}
DETIP_NATIVE(sub_8257A068, supportPinataHelperDastardosFindAccessibleNodeWithLeastNumObstructionsX);

// supportPinataHelperDastardosMakeNodesEitherSideOfObstacleAdjacent(graph, scene, table, footprint, posA, posB, nodeA,
// nodeB): two nodes either side of an obstacle made straight neighbours. Connected (diagonal) neighbours: A moves to
// the corner (A's x, B's z) or (B's x, A's z) that does not block, else B moves to the corner (A's x, B's y and z) or
// (B's x and y, A's z) the obstruction counts and blocks favour. Not neighbours: B becomes the last node of the line
// between them on the same layer as A. Returns 1 when a node moved, 0 when none could. Retail quirk: the line's node
// list is never freed.
uint32_t supportPinataHelperDastardosMakeNodesEitherSideOfObstacleAdjacent(astar::aStarData_s* graph, app::appScene_s* scene, const astar::aStarSurfaceTable_s* surfaces, float footprint, ml::mlVec* posA, ml::mlVec* posB, int32_t* nodeA, int32_t* nodeB) {
  const auto* const grid = reinterpret_cast<const astar::aStarDataPP_s*>(graph);
  int32_t nodeLocal = 0;
  int32_t otherLocal = 0;
  ml::mlVec cornerB;
  ml::mlVec cornerA;
  if (astar::aStarDataPPGetConnectionMaskFromNodeIndices(graph, *nodeA, *nodeB) != 0) {
    cornerA = {posA->x, posA->y, posB->z};
    cornerB = {posB->x, posA->y, posA->z};
    astar::aStarDataPPGetClosestNodeToPosition(graph, posA, &nodeLocal);
    astar::aStarDataPPGetClosestNodeToPosition(graph, &cornerA, &otherLocal);
    if (!NodeBlocked(grid, nodeLocal, otherLocal, surfaces, footprint)) {
      *posA = cornerA;
      astar::aStarDataPPGetClosestNodeToPosition(graph, posA, &nodeLocal);
      *nodeA = nodeLocal;
      return 1;
    }
    astar::aStarDataPPGetClosestNodeToPosition(graph, posA, &otherLocal);
    astar::aStarDataPPGetClosestNodeToPosition(graph, &cornerB, &nodeLocal);
    if (!NodeBlocked(grid, nodeLocal, otherLocal, surfaces, footprint)) {
      *posA = cornerB;
      astar::aStarDataPPGetClosestNodeToPosition(graph, posA, &nodeLocal);
      *nodeA = nodeLocal;
      return 1;
    }
    cornerA.y = posB->y;
    cornerB.y = posB->y;
    astar::aStarDataPPGetClosestNodeToPosition(graph, &cornerA, &otherLocal);
    astar::aStarDataPPGetClosestNodeToPosition(graph, &cornerB, &nodeLocal);
    const int32_t bToA = CountObstructions(scene, posB, &cornerA, surfaces);
    const bool bToBClear = CountObstructions(scene, posB, &cornerB, surfaces) == 0;
    const int32_t aToA = CountObstructions(scene, posA, &cornerA, surfaces);
    const int32_t aToB = CountObstructions(scene, posA, &cornerB, surfaces);
    const int32_t nodeOfA = otherLocal;
    const bool aBlocked = NodeBlocked(grid, nodeOfA, 0, nullptr, 0.0f);
    const int32_t nodeOfB = nodeLocal;
    const bool bBlocked = NodeBlocked(grid, nodeOfB, 0, nullptr, 0.0f);
    // Which corner B moves to, in the original's order of tests: 1 the first, 2 the second, 0 neither.
    int corner = 0;
    if (bToA == 0 && aToA != 0 && aBlocked) {
      corner = 1;
    } else if (bToBClear && (aToB != 0 || bBlocked)) {
      corner = 2;
    } else if (aToA != 0 || aBlocked) {
      corner = 1;
    } else if (aToB != 0) {
      corner = 2;
    }
    if (corner == 0) {
      return 0;
    }
    const ml::mlVec& chosen = corner == 1 ? cornerA : cornerB;
    if (corner == 2) {
      *nodeB = nodeOfB;
    }
    if (corner == 1) {
      *nodeB = nodeOfA;
    }
    *posB = chosen;
    return 1;
  }
  int32_t chosen = -1;
  const astar::aStarNodeList_s* const line = scene::sceneAStarListGrabNodesLine(&scene->aStar, posA, posB);
  if (line == nullptr) {
    return 0;
  }
  const int32_t upper = grid->numberOfNodesBase;
  const int32_t from = *nodeA;
  const uint32_t side = from < upper ? 1u : 2u;
  const int32_t entries = static_cast<int32_t>(line->nodeList.listSize);
  for (int32_t i = 0; i < entries; ++i) {
    const int32_t node = ListNode(line, i);
    if (node == from) {
      continue;
    }
    const uint32_t nodeSide = node < upper ? 1u : 2u;
    if (side == nodeSide) {
      chosen = node;
    }
  }
  *nodeB = chosen;
  *posB = NodePoint(grid, chosen);
  return 1;
}
DETIP_NATIVE(sub_8257A9B8, supportPinataHelperDastardosMakeNodesEitherSideOfObstacleAdjacent);

// supportPinataDastardosGetObstructionNodes(scene, from, to, first, last, node, unused, table, footprint, groundOnly):
// the obstruction on the A* line from `from` to `to` for a footprint. first takes the node before it, last the solid
// node that blocks (when one does), node the node past it; each -1 when there is none. Neighbouring end nodes are
// tested directly; otherwise the line's nodes are walked (only those of the ground layer with groundOnly) until a node
// past the obstruction is found. When the node before is a neighbour of the solid node but not of the node past it,
// the two sides are made neighbours. The original reads groundOnly from its caller's stack (a tenth argument only some
// callers pass). A line the scene could not grab (the original reads guest address 16) walks no nodes.
void supportPinataDastardosGetObstructionNodes(app::appScene_s* scene, const ml::mlVec* from, const ml::mlVec* to, int32_t* first, int32_t* last, int32_t* node, [[maybe_unused]] uint32_t unused, const astar::aStarSurfaceTable_s* surfaces, float footprint, uint32_t groundOnly) {
  *last = -1;
  *first = -1;
  *node = -1;
  const auto* const graph = reinterpret_cast<const astar::aStarDataPP_s*>(scene->aStar.data.get());
  int32_t x = 0;
  int32_t startZ = 0;
  int32_t endZ = 0;
  const int32_t start = GroundNode(graph, from, &x, &startZ);
  const int32_t end = GroundNode(graph, to, &x, &endZ);
  ml::mlVec startPos = NodePoint(graph, start);
  ml::mlVec endPos = NodePoint(graph, end);
  if (ConnectionMask(graph, start, end) != 0) {
    const bool solid = NodeSolid(graph, end, surfaces, footprint);
    if (NodeBlocked(graph, end, start, surfaces, footprint) || NodeBlocked(graph, start, end, surfaces, footprint)) {
      *first = start;
      *(solid ? last : node) = end;
    }
  } else {
    astar::aStarNodeList_s* const line = scene::sceneAStarListGrabNodesLine(&scene->aStar, &startPos, &endPos);
    const int32_t count = line != nullptr ? static_cast<int32_t>(line->nodeList.listSize) : 0;
    int32_t previous = start;
    for (int32_t i = 0; i <= count && *node == -1; ++i) {
      const int32_t at = i == count ? end : ListNode(line, i);
      if (groundOnly != 0 && at >= graph->numberOfNodesBase) {
        continue;
      }
      if (at == previous) {
        continue;
      }
      const bool solid = NodeSolid(graph, at, surfaces, footprint);
      bool hit = NodeBlocked(graph, at, previous, surfaces, footprint) || NodeBlocked(graph, previous, at, surfaces, footprint);
      if (hit && ConnectionMask(graph, at, previous) != 0) {
        const int32_t mask = static_cast<int32_t>(ConnectionMask(graph, at, previous));
        if (mask >= kDiagonalFirst && mask <= kDiagonalLast) {
          hit = supportPinataAStarIsDiagonalNodeBlockedCheckAdjacentNodes(&graph->data, at, previous, surfaces, footprint) != 0;
        }
      }
      if (hit) {
        if (*first == -1) {
          *first = previous;
        }
        if (solid) {
          if (*last == -1) {
            *last = at;
          }
        } else {
          *node = at;
        }
      }
      if (!solid && *last != -1) {
        *node = at;
      }
      previous = at;
    }
    if (line != nullptr) {
      FreeList(line);
    }
  }
  const auto neighbours = [&](const int32_t* other) {
    const int32_t a = *other;
    if (a == -1) {
      return false;
    }
    const int32_t b = *first;
    if (b == -1 || b == a) {
      return false;
    }
    return ConnectionMask(graph, a, b) != 0;
  };
  const bool nodeNext = neighbours(node);
  const bool lastNext = neighbours(last);
  if (nodeNext || !lastNext) {
    return;
  }
  startPos = NodePoint(graph, *first);
  endPos = NodePoint(graph, *last);
  supportPinataHelperDastardosMakeNodesEitherSideOfObstacleAdjacent(const_cast<astar::aStarData_s*>(&graph->data), scene, surfaces, footprint, &startPos, &endPos, first, last);
}
DETIP_NATIVE(sub_8257B850, supportPinataDastardosGetObstructionNodes);

}  // namespace detip::native::support

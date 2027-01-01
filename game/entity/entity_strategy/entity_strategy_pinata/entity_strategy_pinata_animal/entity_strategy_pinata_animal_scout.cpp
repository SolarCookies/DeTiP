// entity_strategy_pinata_animal_scout, native: the scout strategies' shared code: the scout state, its tick and mode
// setter, the approach point and the scout nodes around a blockage, and the obstruction test (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_scout.cpp).

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_obj_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::move;

namespace {

// The scout's modes.
constexpr int32_t kModeApproach = 1;
constexpr int32_t kModeScout = 2;
constexpr int32_t kModeDone = 3;

// A juice owner (pinatajuice_Owner_e) that is no obstruction.
constexpr int32_t kOwnerNotObstruction = 8;

// The node flags of a solid node, and those of a node the scout does not stand on.
constexpr uint16_t kNodeFlagsSolid = 0x78;
constexpr uint32_t kNodeFlagsBlocked = 0xFFFFF800u;

constexpr uint32_t kTraceSteps = 5;

constexpr float kLookSeconds = 5.0f;        // 0x820E6E90
constexpr float kInvestigateSeconds = 20.0f;  // 0x8215C718
constexpr float kSharedNodeRadius = 16.0f;  // 0x8200843C, the shared node search's range (unread)

// A node list destroyed and freed.
void FreeNodeList(astar::aStarNodeList_s* list) {
  if (list != nullptr) {
    ds::dsList2Destruct(&list->nodeList);
    gl::glMemFree(list);
  }
}

// A node pushed onto a node list (a dsList2 of u16, the node shifted left once), the list grown when full.
void PushNode(astar::aStarNodeList_s* list, int32_t node) {
  ds::dsList2_s& nodes = list->nodeList;
  if (static_cast<uint8_t*>(nodes.top) == static_cast<uint8_t*>(nodes.max)) {
    ds::meRealloc(&nodes, nodes.allocSize);
  }
  uint8_t* top = nodes.top;
  nodes.top = top + nodes.blockSize;
  nodes.listSize = static_cast<uint16_t>(nodes.listSize + 1);
  *reinterpret_cast<uint16_t*>(top) = static_cast<uint16_t>((static_cast<uint32_t>(node) << 1) & 0xFFFE);
}

// A node list freed as aStarNodeListFree inlines it: its blocks freed unless kept as a spare, emptied, then freed.
void FreeNodeListInline(astar::aStarNodeList_s* list) {
  ds::dsList2_s& nodes = list->nodeList;
  uint8_t* blocks = nodes.base;
  if (blocks != nullptr && blocks != reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(-1)) && ds::meKeepSpareList(&nodes) == 0) {
    gl::glMemFree(nodes.base);
  }
  nodes.base = nullptr;
  nodes.top = nullptr;
  nodes.max = nullptr;
  nodes.listSize = 0;
  nodes.blockSize = 0;
  nodes.allocSize = 0;
  gl::glMemFree(list);
}

// Whether two nodes are neighbours: a connection mask between them of 1 to 8 (asked twice, as the original does).
bool Adjacent(const astar::aStarData_s* grid, int32_t a, int32_t b) {
  if (astar::aStarDataPPGetConnectionMaskFromNodeIndices(grid, a, b) == 0) {
    return false;
  }
  const int32_t mask = static_cast<int32_t>(astar::aStarDataPPGetConnectionMaskFromNodeIndices(grid, a, b));
  return mask >= 1 && mask <= 8;
}

// mlMap(urgency, 1, 2, low, high).
float MapUrgency(float urgency, float low, float high) {
  return ml::mlMap(urgency, 1.0f, 2.0f, low, high);
}

// A goal turning the animal to a point, then its state popped: the turn goal.
actor::actorMindGoal_TurnToFacePoint_s* AddLookAtPoint(actor::actorMindInst_s* mind) {
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransitionGoal(mind, kTransitionPopState);
  return turn;
}

// A walk to the destination at the scout's urgency, its least top speed made its most.
actor::actorMindGoal_WalkToDestination_s* AddScoutWalk(actor::actorMindInst_s* mind, entityStrategyPinataAnimalInst_s* strategy) {
  auto* walk = GoalAs<actor::actorMindGoal_WalkToDestination_s>(support::supportPinataActorMindGoalAdd_WalkToDestinationX(mind, strategy->_scout.urgency));
  walk->extra.walkTo.rndFracTopSpeed.min = walk->extra.walkTo.rndFracTopSpeed.max;
  return walk;
}

// The approach's path test: the reluctant surfaces allowed or taken away again around it. Modes 0 and 2 change the
// will to cross them; modes 1 and 2 their costs and every avatar's A* effect too (the scene's avatar list).
void AllowReluctantSurfaces(actor::actorMindInst_s* mind, app::appScene_s* scene, uint32_t mode, bool allow, uint32_t wasWilling) {
  if (mode >= 3) {
    return;
  }
  auto* animalMind = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind);
  if (mode != 1) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, allow ? 1u : wasWilling);
    if (mode == 0) {
      return;
    }
  }
  // The original also passes 10 (0x8210A9F4) in f1; the callee does not read it, the cost being fixed.
  entityMindPinataAnimalInstSetReluctantSurfaceCosts(animalMind, allow ? 1u : 0u);
  support::meAffectAStarCallback(&app::appSceneGetObj(scene)->avatarListSentinel, allow ? 0u : 1u);
}

}  // namespace

// meIsAvatarAnObstruction(avatar): no decoy and no avatar whose juice's owner is 8 is; anything else as the support
// code says. The A* occupancy (support::meAffectAStarCallback) asks it of every avatar of a scene.
int32_t meIsAvatarAnObstruction(avatar::avatarInst_s* avatar) {
  if (support::supportPinataObjIsDecoy(avatar) != 0) {
    return 0;
  }
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice != nullptr && juice->owner == kOwnerNotObstruction) {
    return 0;
  }
  return support::supportPinataAvatarIsObstruction(avatar);
}
DETIP_NATIVE(sub_824B17B0, meIsAvatarAnObstruction);

// entityStrategyPinataAnimalScoutTick(strategy, outSucceeded): the approach walks to its point (scouting starts once it
// got there, else the scout ends failed); the scout waits for its goals: a scout that ended well (exit status 2) scouts
// again while it has attempts left, else ends well; statuses 4 and 5 end it failed. 1 once the scout ended (mode 3),
// with outSucceeded 0 when it failed; else 0.
int32_t entityStrategyPinataAnimalScoutTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* outSucceeded) {
  entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
  *outSucceeded = 1;
  const int32_t mode = scout.mode;
  actor::actorMindInst_s* mind = Mind(strategy);
  if (mode == kModeApproach) {
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
      return 0;
    }
    if (reached != 0) {
      if (entityStrategyPinataAnimalScout_meSetMode(strategy, kModeScout) != 0) {
        return 0;
      }
    }
  } else if (mode == kModeScout) {
    if (!GoalListEmpty(mind)) {
      return 0;
    }
    const int32_t status = static_cast<int32_t>(mind->_goal.lastExitStatus);
    if (status == 2) {
      if (scout.attemptsRemaining == 0) {
        *outSucceeded = 1;
        scout.mode = kModeDone;
        return 1;
      }
      if (entityStrategyPinataAnimalScout_meSetMode(strategy, kModeScout) != 0) {
        return 0;
      }
    } else if (status <= 3 || status > 5) {
      return 0;
    }
  } else {
    return 0;
  }
  *outSucceeded = 0;
  scout.mode = kModeDone;
  return 1;
}
DETIP_NATIVE(sub_824B0148, entityStrategyPinataAnimalScoutTick);

// entityStrategyPinataAnimalScout_meSetMode(strategy, mode): the approach generates its point (0 without one) and
// walks there at the scout's urgency; the scout lists the scout and blockage nodes, picks a random pair from the node
// nearest the animal and goes to scout it (the scout point and first blocked point kept, one attempt used), 1 when it
// could; the lists are freed. Other modes just record themselves (1). Stage 1 reuses one word of its frame for the
// blockage list and then the start node; here each has its own local.
int32_t entityStrategyPinataAnimalScout_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
  avatar::avatarInst_s* actor = Actor(strategy);
  scout.mode = static_cast<int32_t>(mode);
  const int32_t state = static_cast<int32_t>(mode);
  if (state == kModeApproach) {
    if (entityStrategyPinataAnimalScoutGenerateApproachPoint(strategy, &scout.approachPointWp, &scout.firstBlockedWp, &scout.destinationWp, static_cast<uint32_t>(scout.blockageCriteria)) == 0) {
      return 0;
    }
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.urgency = scout.urgency;
    context.allowClipping = 1;
    context.makeDestinationSafe = 0;
    meMoveToPosition(&context, &scout.approachPointWp);
    return 1;
  }
  if (state != kModeScout) {
    return 1;
  }
  astar::aStarNodeList_s* scoutList = nullptr;
  astar::aStarNodeList_s* blockageList = nullptr;
  int32_t result = 0;
  const uint32_t listed = meGenerateScoutNodeList(strategy, &scoutList, &blockageList);
  if (listed != 0) {
    // Retail quirk: without a path search the grid is read from guest address 16.
    astar::aStarInst_s* search = PathSearch(actor);
    const astar::aStarData_s* grid = search->data;
    mlVec pos;
    avatar::avatarPosGet(actor, &pos);
    int32_t start = 0;
    astar::aStarDataPPGetClosestNodeToPosition(grid, &pos, &start);
    int32_t scoutNode = 0;
    int32_t blocked = 0;
    if (meChooseRandomScoutNode(&scoutNode, &blocked, scoutList, blockageList, start) != 0) {
      if (meGoToScoutPoint(strategy, scoutNode, blocked, start) != 0) {
        result = 1;
        scout.firstBlockedWp = GraphNode(grid, blocked)->position;
        scout.approachPointWp = GraphNode(grid, scoutNode)->position;
        --scout.attemptsRemaining;
      }
    }
  }
  FreeNodeList(scoutList);
  FreeNodeList(blockageList);
  return result;
}
DETIP_NATIVE(sub_824B0718, entityStrategyPinataAnimalScout_meSetMode);

// entityPinataStrategyAnimalScout_Serialise(stream, scout): the scout's state (52 bytes): mode, blockageCriteria,
// attemptsRemaining, urgency and the three way point vecs.
int32_t entityPinataStrategyAnimalScout_Serialise(serialise::serialiseStream_s* stream, entityPinataStrategyAnimalScout_s* scout) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, 52);
  RWIntLeaveSuccess(stream, &scout->mode, "mode");
  RWIntLeaveSuccess(stream, &scout->blockageCriteria, "blockageCriteria");
  RWInt(stream, &scout->attemptsRemaining, "attemptsRemaining");
  RWFloat(stream, &scout->urgency, "urgency");
  RWStructure(stream, &scout->destinationWp, "destinationWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &scout->approachPointWp, "approachPointWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &scout->firstBlockedWp, "firstBlockedWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824B19E0, entityPinataStrategyAnimalScout_Serialise);

// entityStrategyPinataAnimalScoutGenerateApproachPoint(strategy, out, outBlocked, target, mode): the point to scout
// from and the first blocked point on the way to target. The animal's own node (or, when that is solid, blocked or too
// small for its front, the nearest safe node of its trap) is where the path test starts; with the reluctant surfaces
// allowed by mode it must reach target. Off the path finder, the last blocked step of that path gives the two nodes:
// out at the first, outBlocked at the second when they are neighbours; otherwise a node both share (on a random side):
// blocked it becomes outBlocked, unblocked it becomes out and the second node outBlocked. 1 with the points, else 0.
// Stage 1 keeps the start node, then the path, then the first node in one word of its frame; here each has its own.
uint32_t entityStrategyPinataAnimalScoutGenerateApproachPoint(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, ml::mlVec* outBlocked, const ml::mlVec* target, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::scenePathObject_s* pathObject = PathObject(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (pathObject == nullptr) {
    return 0;
  }
  astar::aStarInst_s* aStar = scene::scenePathObjectGetAStarInstance(pathObject);
  if (aStar == nullptr) {
    return 0;
  }
  astar::aStarData_s* grid = aStar->data;
  const astar::aStarSurfaceTable_s* costs = &aStar->surfaces;
  mlVec position;
  avatar::avatarPosGet(actor, &position);
  int32_t node = 0;
  astar::aStarDataPPGetClosestNodeToPosition(scene::scenePathObjectGetAStarInstance(pathObject)->data, &position, &node);
  actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
  const float front = StandSpace(body);
  pinataobj::pinataobjAffectAStar(actor, 0u);

  // The start: the animal's own position, unless its node will not take it.
  bool ownNode = !astar::aStarDataIsSolid(grid, node, costs);
  if (ownNode) {
    const astar::aStarNodeData_s* record = GraphNode(grid, node);
    if ((record->flags & kNodeFlagsBlocked) != 0) {
      ownNode = false;
    } else {
      const float clearance = record->freeSpaceRadius;
      ownNode = front == 0.0f || clearance == 0.0f || !(front > clearance);
    }
  }
  if (ownNode) {
    avatar::avatarPosGet(actor, &position);
  } else if (meFindNearestSafeNodeInTrap(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), &position, grid, node, costs, front) == 0) {
    pinataobj::pinataobjAffectAStar(actor, 1u);
    return 0;
  }
  pinataobj::pinataobjAffectAStar(actor, 1u);
  astar::aStarInstReset(aStar);

  // The path test, with the reluctant surfaces allowed as the mode says.
  const uint32_t wasWilling = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces;
  AllowReluctantSurfaces(mind, actor->scene, mode, true, wasWilling);
  ds::dsList_s* path = nullptr;
  const uint32_t reachable = support::supportPinataAStarReachCanPathFromActorToPosition(&path, actor, &position, target, 1u);
  AllowReluctantSurfaces(mind, actor->scene, mode, false, wasWilling);
  if (reachable == 0) {
    return 0;
  }

  // The last blocked step of the path, found off the path finder.
  actor::actorInstAStarUnregister(actor);
  int32_t first = 0;
  int32_t second = 0;
  const uint32_t found = support::supportAStarPathGetClosestNodeToBlockage(&first, &second, path, costs, front, grid);
  scene::scenePathObject_s* actorPathObject = PathObject(actor);
  if (actorPathObject != nullptr) {
    scene::scenePathObjectAStarRegister(actorPathObject);
    scene::scenePathObjectSetExtraCostZone(actorPathObject);
  }
  if (found == 0) {
    return 0;
  }
  *out = GraphNode(grid, first)->position;
  const mlVec secondPos = GraphNode(grid, second)->position;
  position = secondPos;
  if (support::supportPinataAStarNodesAreAdjacent(grid, first, second) != 0) {
    *outBlocked = secondPos;
    return 1;
  }

  // Not neighbours: a node both share, on a random side.
  const uint32_t side = static_cast<int32_t>(ml::NextRandomSeed()) > 0 ? 1u : 0u;
  const int32_t shared = support::supportPinataAStarNodesGetSharedAdjacentNode(grid, out, &position, nullptr, side, kSharedNodeRadius);
  if (support::supportPinataAStarIsNodeBlocked(aStar->data, shared, first, costs, front) != 0) {
    *outBlocked = GraphNode(grid, shared)->position;
    return 1;
  }
  *outBlocked = position;
  *out = GraphNode(grid, shared)->position;
  return 1;
}
DETIP_NATIVE(sub_824B0218, entityStrategyPinataAnimalScoutGenerateApproachPoint);

// meGenerateScoutNodeList(strategy, outScout, outBlockage): with the animal off the path finder, the path from an
// unblocked starting node near the first blocked point traced to where it is blocked: the scout nodes and blockage
// nodes it passes, made adjacent pairs. The animal is put back on the path finder. 1 when a trace was made, else 0.
uint32_t meGenerateScoutNodeList(entityStrategyPinataAnimalInst_s* strategy, astar::aStarNodeList_s** outScout, astar::aStarNodeList_s** outBlockage) {
  avatar::avatarInst_s* actor = Actor(strategy);
  astar::aStarInst_s* data = PathSearch(actor);
  uint32_t traced = 0;
  if (data == nullptr) {
    return 0;
  }
  astar::aStarData_s* grid = data->data;
  const astar::aStarNodeList_s* candidates = PathObject(actor) != nullptr ? scene::scenePathObjectGetNodeList(PathObject(actor)) : nullptr;
  const float space = StandSpace(ActorBody(actor));
  actor::actorInstAStarUnregister(actor);
  entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
  int32_t blockedNode = 0;
  int32_t approachNode = 0;
  astar::aStarDataPPGetClosestNodeToPosition(grid, &scout.firstBlockedWp, &blockedNode);
  astar::aStarDataPPGetClosestNodeToPosition(grid, &scout.approachPointWp, &approachNode);
  const astar::aStarSurfaceTable_s* costs = &data->surfaces;
  mlVec startWp;
  if (meSelectUnblockedStartingNodeWp(strategy, &startWp, candidates, blockedNode, approachNode, costs, space) != 0) {
    traced = support::supportPinataAStarTraceBlocked(grid, outScout, outBlockage, data, &startWp, &scout.firstBlockedWp, kTraceSteps, space);
    if (traced != 0) {
      meMakeScoutAndBlockageNodesAdjacentOnly(strategy, outScout, outBlockage, data->data, costs);
    }
  }
  scene::scenePathObject_s* object = PathObject(actor);
  if (object != nullptr) {
    scene::scenePathObjectAStarRegister(object);
    scene::scenePathObjectSetExtraCostZone(object);
  }
  return traced;
}
DETIP_NATIVE(sub_824B0940, meGenerateScoutNodeList);

// meChooseRandomScoutNode(outScout, outBlocked, scoutList, blockageList, start): a random scout node other than start,
// with its blockage node. 1, or 0 with both set to -1 when there is none.
uint32_t meChooseRandomScoutNode(int32_t* outScout, int32_t* outBlocked, const astar::aStarNodeList_s* scoutList, const astar::aStarNodeList_s* blockageList, int32_t start) {
  astar::aStarData_s* grid = scoutList->data;
  astar::aStarNodeList_s* scouts = astar::aStarNodeListAlloc(grid);
  astar::aStarNodeList_s* blockages = astar::aStarNodeListAlloc(grid);
  const auto* end = static_cast<const uint16_t*>(static_cast<const void*>(static_cast<uint8_t*>(scoutList->nodeList.top)));
  const auto* entry = static_cast<const uint16_t*>(static_cast<const void*>(static_cast<uint8_t*>(scoutList->nodeList.base)));
  const auto* blockage = static_cast<const uint16_t*>(static_cast<const void*>(static_cast<uint8_t*>(blockageList->nodeList.base)));
  for (; entry < end; ++entry, ++blockage) {
    const int32_t node = *entry >> 1;
    if (node == start) {
      continue;
    }
    PushNode(scouts, node);
    PushNode(blockages, *blockage >> 1);
  }
  uint32_t chosen = 0;
  const uint32_t count = scouts->nodeList.listSize;
  if (count != 0) {
    const uint32_t seed = ml::NextRandomSeed();
    const float range = static_cast<float>(count);
    const uint32_t index = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(ml::RandomUnit(seed) * range));
    chosen = 1;
    const int32_t blocked = NodeListEntry(blockages, index);
    const int32_t scout = NodeListEntry(scouts, index);
    *outBlocked = blocked;
    *outScout = scout;
  } else {
    *outScout = -1;
    *outBlocked = -1;
  }
  FreeNodeListInline(scouts);
  FreeNodeListInline(blockages);
  return chosen;
}
DETIP_NATIVE(sub_824B0AE8, meChooseRandomScoutNode);

// meGoToScoutPoint(strategy, scoutNode, blockedNode, start): the scout's goals: walk to the scout node, look at it,
// walk there again, look at the blockage and investigate it, look back toward the destination, look at the blockage
// again and investigate, with waits between (their length mapped from the urgency), then clear the goals if the last
// one fails. 0 when the scout node is the start, else 1.
uint32_t meGoToScoutPoint(entityStrategyPinataAnimalInst_s* strategy, int32_t scoutNode, int32_t blockedNode, int32_t start) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (scoutNode == start) {
    return 0;
  }
  // Retail quirk: without a path search the original reads its grid through guest address 0.
  const astar::aStarData_s* grid = PathSearch(actor)->data;
  const float urgency = strategy->_scout.urgency;
  const float waitLeast = MapUrgency(urgency, 1.0f, 0.5f);
  const float waitMost = MapUrgency(urgency, 2.0f, 1.0f);
  const mlVec scoutAt = GraphNode(grid, scoutNode)->position;
  const mlVec blockedAt = GraphNode(grid, blockedNode)->position;
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  GoalAs<actor::actorMindGoal_SetDestinationToPoint_s>(AddGoal(mind, actor::actorMindGoalId_SetDestinationToPoint))->extra.targetPosition = scoutAt;
  AddScoutWalk(mind, strategy);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  auto* lookAtScout = AddLookAtPoint(mind);
  lookAtScout->extra.tolerance = kLookSeconds;
  lookAtScout->extra.targetPosition = scoutAt;
  GoalAs<actor::actorMindGoal_SetDestinationToPoint_s>(AddGoal(mind, actor::actorMindGoalId_SetDestinationToPoint))->extra.targetPosition = scoutAt;
  AddScoutWalk(mind, strategy)->extra.dontRunIfLastGoalFailed = 1;
  AddWaitGoal(mind, waitLeast, waitMost);
  auto* lookAtBlockage = AddLookAtPoint(mind);
  lookAtBlockage->extra.targetPosition = blockedAt;
  lookAtBlockage->extra.tolerance = kInvestigateSeconds;
  AddTransitionThenStand(mind, kTransitionInvestigate);
  AddWaitGoal(mind, waitLeast, waitMost);
  auto* lookAtDestination = AddLookAtPoint(mind);
  lookAtDestination->extra.tolerance = kLookSeconds;
  lookAtDestination->extra.targetPosition = strategy->_scout.destinationWp;
  lookAtDestination->extra.tolerance = kInvestigateSeconds;
  AddWaitGoal(mind, waitLeast, waitMost);
  auto* lookAgain = AddLookAtPoint(mind);
  lookAgain->extra.targetPosition = blockedAt;
  lookAgain->extra.tolerance = kInvestigateSeconds;
  AddTransitionThenStand(mind, kTransitionInvestigate);
  AddWaitGoal(mind, waitLeast, waitMost);
  support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  return 1;
}
DETIP_NATIVE(sub_824B0D60, meGoToScoutPoint);

// meMakeScoutAndBlockageNodesAdjacentOnly(strategy, scoutHolder, blockageHolder, grid, costs): the traced pairs kept
// only where the scout and blockage nodes are neighbours, or replaced by the unblocked node the two share; the
// holders get the new lists and the old ones are freed.
void meMakeScoutAndBlockageNodesAdjacentOnly(entityStrategyPinataAnimalInst_s* strategy, astar::aStarNodeList_s** scoutHolder, astar::aStarNodeList_s** blockageHolder, astar::aStarData_s* grid, const astar::aStarSurfaceTable_s* costs) {
  const uint32_t count = (*scoutHolder)->nodeList.listSize;
  astar::aStarNodeList_s* scouts = astar::aStarNodeListAlloc(grid);
  astar::aStarNodeList_s* blockages = astar::aStarNodeListAlloc(grid);
  for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
    const int32_t scout = NodeListEntry(*scoutHolder, static_cast<uint32_t>(i));
    const int32_t blockage = NodeListEntry(*blockageHolder, static_cast<uint32_t>(i));
    if (Adjacent(grid, scout, blockage)) {
      PushNode(scouts, scout);
      PushNode(blockages, blockage);
      continue;
    }
    int32_t shared = 0;
    if (meGetSharedAdjacentUnblockedNode(strategy, blockage, scout, grid, costs, &shared) == 0) {
      continue;
    }
    *static_cast<uint16_t*>(ds::dsList2Insert(&scouts->nodeList)) = static_cast<uint16_t>((static_cast<uint32_t>(shared) << 1) & 0xFFFE);
    *static_cast<uint16_t*>(ds::dsList2Insert(&blockages->nodeList)) = static_cast<uint16_t>((static_cast<uint32_t>(blockage) << 1) & 0xFFFE);
  }
  FreeNodeListInline(*scoutHolder);
  FreeNodeListInline(*blockageHolder);
  *scoutHolder = scouts;
  *blockageHolder = blockages;
}
DETIP_NATIVE(sub_824B10E8, meMakeScoutAndBlockageNodesAdjacentOnly);

// meGetSharedAdjacentUnblockedNode(strategy, a, b, grid, costs, out): for neighbouring nodes a and b, a node both
// share (first on the one side, then the other) that is not blocked from a and is safe for the animal. 1 with it in
// out, else 0.
uint32_t meGetSharedAdjacentUnblockedNode(entityStrategyPinataAnimalInst_s* strategy, int32_t a, int32_t b, astar::aStarData_s* grid, const astar::aStarSurfaceTable_s* costs, int32_t* out) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const float space = StandSpace(ActorBody(actor));
  if (astar::aStarDataPPGetConnectionMaskFromNodeIndices(grid, a, b) == 0) {
    return 0;
  }
  const mlVec posA = GraphNode(grid, a)->position;
  const mlVec posB = GraphNode(grid, b)->position;
  for (uint32_t pass = 0; pass < 2; ++pass) {
    const int32_t node = support::supportPinataAStarNodesGetSharedAdjacentNode(grid, &posA, &posB, nullptr, pass == 0 ? 1u : 0u, kSharedNodeRadius);
    const mlVec shared = GraphNode(grid, node)->position;
    if (support::supportPinataAStarIsNodeBlocked(grid, node, a, costs, space) != 0) {
      if (pass == 0) {
        continue;
      }
      return 0;
    }
    if (support::supportPinataAStarIsWpSafeForActorX(actor, &shared, 0u) != 0) {
      *out = node;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_824B1340, meGetSharedAdjacentUnblockedNode);

// meSelectUnblockedStartingNodeWp(strategy, out, candidates, start, alternative, costs, space): the first candidate
// node (not the start) reachable from the start, directly when they are neighbours and it is not blocked, else
// through a shared unblocked node, whose position is safe for the animal; failing that the alternative node when it
// neighbours the start, is not blocked and is safe. 1 with the position in out, else 0.
uint32_t meSelectUnblockedStartingNodeWp(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const astar::aStarNodeList_s* candidates, int32_t start, int32_t alternative, const astar::aStarSurfaceTable_s* costs, float space) {
  const auto* end = static_cast<const uint16_t*>(static_cast<const void*>(static_cast<uint8_t*>(candidates->nodeList.top)));
  const auto* entry = static_cast<const uint16_t*>(static_cast<const void*>(static_cast<uint8_t*>(candidates->nodeList.base)));
  astar::aStarData_s* grid = candidates->data;
  avatar::avatarInst_s* actor = Actor(strategy);
  mlVec pos;
  uint32_t found = 0;
  for (; entry < end && found == 0; ++entry) {
    const int32_t node = *entry >> 1;
    if (start == node) {
      continue;
    }
    const astar::aStarNodeData_s* at = nullptr;
    if (Adjacent(grid, start, node)) {
      if (support::supportPinataAStarIsNodeBlocked(grid, node, start, costs, space) != 0) {
        continue;
      }
      at = GraphNode(grid, node);
    } else {
      int32_t shared = 0;
      if (meGetSharedAdjacentUnblockedNode(strategy, start, node, grid, costs, &shared) == 0) {
        continue;
      }
      at = GraphNode(grid, shared);
    }
    pos = at->position;
    if (support::supportPinataAStarIsWpSafeForActorX(actor, &pos, 0u) == 0) {
      continue;
    }
    found = 1;
    *out = pos;
  }
  if (found != 0) {
    return found;
  }
  // Retail quirk: without a path search the original reads its grid through guest address 0.
  astar::aStarData_s* alternativeGrid = PathSearch(Actor(strategy))->data;
  if (!Adjacent(alternativeGrid, start, alternative) || support::supportPinataAStarIsNodeBlocked(alternativeGrid, alternative, start, costs, space) != 0) {
    return 0;
  }
  pos = GraphNode(alternativeGrid, alternative)->position;
  if (support::supportPinataAStarIsWpSafeForActorX(actor, &pos, 0u) == 0) {
    return 0;
  }
  *out = pos;
  return 1;
}
DETIP_NATIVE(sub_824B1568, meSelectUnblockedStartingNodeWp);

// meFindNearestSafeNodeInTrap(mind, out, grid, node, costs, limit): the nodes of the mind's trap sorted by distance
// from node; the first one that is not solid (its flags 0x78 clear), whose surface the costs allow, with no flags
// above 0x7FF, and whose clearance is unset or at least the limit (or no limit). 1 with its position in out, else 0.
uint32_t meFindNearestSafeNodeInTrap(entityMindPinataAnimalInst_s* mind, ml::mlVec* out, astar::aStarData_s* grid, int32_t node, const astar::aStarSurfaceTable_s* costs, float limit) {
  const astar::aStarNodeList_s* trap = mind->_trapped.trapNodes;
  const mlVec from = GraphNode(grid, node)->position;
  Ptr<astar::aStarNodeList_s> list = astar::aStarNodeListAlloc(grid);
  astar::aStarNodeListConcat(&list, trap);
  astar::aStarNodeListSortedRelativeTo(list, &from, 1);
  const auto* end = static_cast<const uint16_t*>(static_cast<const void*>(static_cast<uint8_t*>(list->nodeList.top)));
  for (const auto* entry = static_cast<const uint16_t*>(static_cast<const void*>(static_cast<uint8_t*>(list->nodeList.base))); entry < end; ++entry) {
    const int32_t candidate = *entry >> 1;
    const astar::aStarNodeData_s* record = GraphNode(grid, candidate);
    if ((record->flags & kNodeFlagsSolid) != 0) {
      continue;
    }
    if (costs != nullptr) {
      uint32_t surface = record->overrideSurface;
      if (surface == 0) {
        surface = record->surface;
      }
      if (costs->costs[surface & 0xFF] == 0.0f) {
        continue;
      }
    }
    if ((record->flags & kNodeFlagsBlocked) != 0) {
      continue;
    }
    const float clearance = record->freeSpaceRadius;
    if (!(limit == 0.0f) && !(clearance == 0.0f) && limit > clearance) {
      continue;
    }
    ds::dsList2Destruct(&list->nodeList);
    gl::glMemFree(list);
    *out = GraphNode(grid, candidate)->position;
    return 1;
  }
  FreeNodeListInline(list);
  return 0;
}
DETIP_NATIVE(sub_824B1810, meFindNearestSafeNodeInTrap);

}  // namespace detip::native::entity

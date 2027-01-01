// support_pinata_astar, native: the pinata code's use of the scene's A* graph: which nodes are blocked, exclusion zones
// that make nodes costly, the actors that occupy nodes, gates, surface costs and the conversions between surface units
// and nodes.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pathignore.h"
#include "game/entity/entity_mind_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_pending.h"
#include "game/support/support_pinata_world_support.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

using namespace world;
namespace fpu = ml::fpu;

namespace {

constexpr float kCostNear = 5.0f;         // 0x820E6E90
constexpr float kCostFar = -5.0f;         // 0x821611B4
constexpr float kShareRange = 16.0f;      // 0x8200843C
constexpr float kCostBlocked = 20.0f;     // 0x8215C718
constexpr float kCostTender = 10.0f;      // 0x8210A9F4
constexpr float kUnitsPerNode = 0.0625f;  // 0x821611C8
constexpr float kQuarterTurn = 0.785398185253143310546875f;       // 0x821613E4 (0x3F490FDB), pi / 4
constexpr float kMinusQuarterTurn = -0.785398185253143310546875f;  // 0x82161510 (0xBF490FDB)
constexpr float kTransitionCost = 30.0f;  // 0x820E74F4, the influence map defaults (0x820E74D0) +36
constexpr float kNearlyEqual = 1.99999994947575e-07f;  // 0x82161288 (0x3456BF95)
constexpr float kOffRegionSpace = 8.0f;   // 0x82152408: the most space off the garden's walkable region

// The garden region a pinata walks in, and the region the units to nodes conversion measures.
constexpr uint32_t kRegionGardenWalkable = 3;
constexpr uint32_t kRegionGardenSurface = 2;

// The pinata class whose hungry members may pass gates, and the strategies of the wild pinatas the region check lets by.
constexpr uint32_t kTagClassAnimal = 2;
constexpr uint32_t kStrategyWildRoam = 1094;  // wild unless its body says it settled (flag +1139)
constexpr uint32_t kStrategyWild = 1239;
constexpr uint32_t kBodyFlagSettled = 1120 - 1040;  // set once the pinata has come to rest
constexpr uint32_t kBodyFlagTamed = 1139 - 1040;

// The ignore reasons meAddAllGatesToActorIgnoreList leaves alone.
constexpr int32_t kGateReasonFirstKept = 7;
constexpr int32_t kGateReasonLastKept = 8;

// The costly surface transitions (0x82BA616C): 18 pairs of surface ids, each marked both ways in the 27 by 27 bit
// table of a search's surface transitions.
struct SurfacePair {
  uint8_t from;
  uint8_t to;
};

constexpr SurfacePair kCostlyTransitions[] = {
    {18, 23}, {5, 23}, {3, 23}, {19, 23}, {20, 23}, {21, 23}, {22, 23}, {25, 23}, {26, 23},
    {18, 24}, {5, 24}, {3, 24}, {19, 24}, {20, 24}, {21, 24}, {22, 24}, {25, 24}, {26, 24},
};

constexpr uint32_t kSurfaceKinds = 27;
constexpr uint32_t kTransitionBits = kSurfaceKinds * kSurfaceKinds;  // 729
constexpr uint32_t kTransitionBytes = 92;

// The four directions supportPinataAStarNodeAdjustWp pushes a waypoint off its node in (0x820E6260): +x, -z, -x, +z.
constexpr ml::mlVec kAdjustDirections[] = {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
constexpr uint32_t kAdjustDirectionCount = 4;
constexpr uint32_t kFencePanelsBlocking = 0x1B;  // the panel bits that stop a pushed waypoint (sides 1 and 2, 8, 16)

// The states of a path search (aStarInst_s.status) the path to an actor tests.
constexpr uint32_t kInstStateIdle = 0;
constexpr uint32_t kInstStateCalculating = 1;
constexpr uint32_t kInstStateContinuing = 2;
constexpr uint32_t kInstStateDone = 3;

// The node flag bits the path to an actor clears on the target's node meanwhile: the occupants (bits 11 up) and the
// solid count (bits 3 to 6).
constexpr uint16_t kNodeLowFlags = 0x07FF;
constexpr uint16_t kNodeSolidCountMask = 0x0078;

// The space a pinata takes on the A* graph.
float StandSpace(avatar::avatarInst_s* actor) {
  return pinataactor::StandSpace(BodyOf(actor));
}

// The closest A* node to pos, -1 without A* data or a node.
int32_t ClosestNode(const astar::aStarData_s* data, const ml::mlVec* pos, int32_t* node) {
  if (data == nullptr || !astar::aStarDataPPGetClosestNodeToPosition(data, pos, node)) {
    return -1;
  }
  return *node;
}

// The transition bit table of a search's surface table, made on first use: a cleared dsBitArray_s of 729 bits in 92
// bytes after its header.
void EnsureTransitionTable(astar::aStarSurfaceTable_s* surfaces) {
  if (surfaces->transitionMask != nullptr) {
    return;
  }
  auto* table = static_cast<ds::dsBitArray_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(ds::dsBitArray_s)) + kTransitionBytes));
  if (table != nullptr) {
    table->numberOfBits = kTransitionBits;
    table->numberOfBytes = kTransitionBytes;
    table->base = reinterpret_cast<uint8_t*>(table + 1);
  }
  surfaces->transitionMask = table;
}

// The bit of the transition from one surface to another set.
void MarkTransition(astar::aStarSurfaceTable_s* surfaces, uint32_t from, uint32_t to) {
  EnsureTransitionTable(surfaces);
  uint8_t* bits = surfaces->transitionMask->base;
  const uint32_t index = (from & 0xFFu) * kSurfaceKinds + (to & 0xFFu);
  bits[index >> 3] = static_cast<uint8_t>(bits[index >> 3] | (1u << (index & 7u)));
}

// The guest address the serialise module numbers supportPinataAStarFillIsNodeClear by.
constexpr uint32_t kFillIsNodeClearAddress = 0x8255FBD8;

}  // namespace

// supportPinataAStarRemoveGatesIfPathable(actor, a, b): for a hungry animal whose juice's stats let it path through
// gates, every gate put on its path ignore list (a and b passed on) and its mind's path ignore list ticked. Nonzero
// when it was. The tag class word (+0x88) is what stage 1 calls the pinata's state.
uint32_t supportPinataAStarRemoveGatesIfPathable(avatar::avatarInst_s* actor, uint32_t a, float b) {
  if (actor->_pinata.tagClass != kTagClassAnimal) {
    return 0;
  }
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const stats::statsCommon_s* stats = juice != nullptr ? UnitStats(juice->statsUnit) : nullptr;
  // Retail quirk: without stats the flag is read at guest address 1648; natively there is nothing to read.
  if (stats == nullptr || stats::statsActorAnimalGetPathsThroughGates(stats) == 0) {
    return 0;
  }
  actor::actorMindInst_s* mind = MindOf(actor);
  meAddAllGatesToActorIgnoreList(actor, a, b);
  entity::entityMindPinataAnimalPathIgnorePreTick(entity::EntityAnimalMindOf(mind));
  return 1;
}
DETIP_NATIVE(sub_8255EFC0, supportPinataAStarRemoveGatesIfPathable);

// supportPinataAStarDoExclusionZoneCircle(scene, pos, a, solid, near, data, radius): the nodes of a ring (a full disc
// when solid, else the outer 4) made costlier by 5 (near) or cheaper by 5, and the influence map told the passibility
// changed.
void supportPinataAStarDoExclusionZoneCircle(app::appScene_s* scene, const ml::mlVec* pos, uint32_t a, uint32_t solid, uint32_t nearCost, uint32_t data, float radius) {
  float inner = 0.0f;
  if (solid == 0) {
    const float edge = radius - 4.0f;
    inner = std::max(edge, 0.0f);
  }
  const float cost = nearCost != 0 ? kCostNear : kCostFar;
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabNodes(&scene->aStar, pos, inner, radius);
  if (nodes == nullptr) {
    return;
  }
  supportPinataAStarDoExclusionZoneLine(scene, nodes, a, 1u, data, cost);
  scene::scenePinataIMapLogPassibilityDirtyDonut(PinataOf(scene)->iMap, pos, inner, radius);
  ds::dsList2Destruct(&nodes->nodeList);
  gl::glMemFree(nodes);
}
DETIP_NATIVE(sub_8255F320, supportPinataAStarDoExclusionZoneCircle);

// supportPinataAStarIsZoneOccupied(scene, pos, radius): nonzero when a node within radius of pos has an occupant.
int32_t supportPinataAStarIsZoneOccupied(app::appScene_s* scene, const ml::mlVec* pos, float radius) {
  scene::sceneAStarWorkspace_s* list = &scene->aStar;
  if (list->data == nullptr) {
    return 0;
  }
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabNodes(list, pos, 0.0f, radius);
  int32_t occupied = 0;
  const int32_t count = nodes->nodeList.listSize;
  for (int32_t i = 0; i < count; ++i) {
    if (IsOccupied(NodeOf(nodes->data, ListNode(nodes, i)))) {
      occupied = 1;
      break;
    }
  }
  ds::dsList2Destruct(&nodes->nodeList);
  gl::glMemFree(nodes);
  return occupied;
}
DETIP_NATIVE(sub_8255F410, supportPinataAStarIsZoneOccupied);

// supportPinataAStarDoExclusionZoneLine(scene, nodes, a, b, c, cost): every node of the list made costlier by |cost|
// (cheaper for a negative cost), never below 1. The original handles four nodes a step with the operands of the add
// the other way round from the rest, which gives the same sums.
void supportPinataAStarDoExclusionZoneLine(app::appScene_s* scene, astar::aStarNodeList_s* nodes, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, float cost) {
  const int32_t count = nodes->nodeList.listSize;
  const astar::aStarData_s* data = scene->aStar.data;
  const float sign = cost >= 0.0f ? 1.0f : -1.0f;
  const bool raise = sign == 1.0f;
  const float amount = std::fabs(cost);
  for (int32_t i = 0; i < count; ++i) {
    astar::aStarNodeData_s* node = NodeOf(data, ListNode(nodes, i));
    const float current = node->extraCostScale;
    const float next = raise ? current + amount : current - amount;
    node->extraCostScale = next;
    if (!(next >= 1.0f)) {
      node->extraCostScale = 1.0f;
    }
  }
}
DETIP_NATIVE(sub_8255F688, supportPinataAStarDoExclusionZoneLine);

// supportPinataAStarAllActorsAffectAStar(scene, affect): every actor of the scene's list registered on the A* graph
// with its path object's extra cost zone (and the object's callback told), or unregistered.
void supportPinataAStarAllActorsAffectAStar(app::appScene_s* scene, uint32_t affect) {
  ds::dsLinkedListNode_s* link = scene->obj.actorListSentinel.nextPtr;
  if (affect != 0) {
    while (link != nullptr) {
      avatar::avatarInst_s* actor = AvatarOf(reinterpret_cast<actor::actorInst_s*>(link));
      scene::scenePathObject_s* object = actor->_pathObject.pathObject;
      ds::dsLinkedListNode_s* next = link->nextPtr;
      if (object != nullptr) {
        if (object->nodeList != nullptr) {
          scene::sceneAStarListRegister(object->nodeList, static_cast<int32_t>(object->representation));
          if (object->nodeListUpdated != nullptr && object->nodeList != nullptr) {
            object->nodeListUpdated(object->pathObjectWorkspace->scene, object->nodeList, object->representation);
          }
        }
        scene::scenePathObjectSetExtraCostZone(object);
      }
      link = next;
    }
    return;
  }
  while (link != nullptr) {
    ds::dsLinkedListNode_s* next = link->nextPtr;
    actor::actorInstAStarUnregister(AvatarOf(reinterpret_cast<actor::actorInst_s*>(link)));
    link = next;
  }
}
DETIP_NATIVE(sub_8255F8A8, supportPinataAStarAllActorsAffectAStar);

// supportPinataAStarIsActorOnAStar(actor): nonzero when the A* node closest to the actor is solid for its search's
// surface table.
uint32_t supportPinataAStarIsActorOnAStar(avatar::avatarInst_s* actor) {
  astar::aStarInst_s* inst = actor->_pathObject.pathObject->aStarInstance;
  const astar::aStarData_s* data = inst->data;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  // Retail quirk: the node is left as the stack held it when no node is found; natively it starts at 0.
  int32_t node = 0;
  astar::aStarDataPPGetClosestNodeToPosition(data, &pos, &node);
  return astar::aStarDataIsSolid(data, node, &inst->surfaces) ? 1u : 0u;
}
DETIP_NATIVE(sub_8255FAB8, supportPinataAStarIsActorOnAStar);

// supportPinataAStarIsNodeBlocked(data, node, from, surfaces, size): nonzero when the node cannot be entered (from a
// node it is not connected to, solid, occupied, or too small for size).
int32_t supportPinataAStarIsNodeBlocked(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size) {
  if (from != -1 && !astar::_aStarDataPPAreNodesConnected(aStarData, node, from)) {
    return 1;
  }
  if (astar::aStarDataIsSolid(aStarData, node, surfaces)) {
    return 1;
  }
  const astar::aStarNodeData_s* entry = NodeOf(aStarData, node);
  if (IsOccupied(entry)) {
    return 1;
  }
  return IsTooSmall(entry, size) ? 1 : 0;
}
DETIP_NATIVE(sub_8255FB28, supportPinataAStarIsNodeBlocked);

// supportPinataAStarIsNodeBlockedIgnoreOccupancy(data, node, from, surfaces, size): as supportPinataAStarIsNodeBlocked,
// occupants left out.
int32_t supportPinataAStarIsNodeBlockedIgnoreOccupancy(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size) {
  return supportPinataAStarIsNodeBlockedEx(aStarData, node, from, surfaces, size, 0u);
}
DETIP_NATIVE(sub_8255FBD0, supportPinataAStarIsNodeBlockedIgnoreOccupancy);

// supportPinataAStarFillIsNodeClear(node, from, depth, context): the flood fill's inclusion test (an
// imapPropagateFillCallback): nonzero when the node is clear for the context's avatar: not solid, unoccupied, big
// enough.
int32_t supportPinataAStarFillIsNodeClear(int32_t node, [[maybe_unused]] int32_t from, [[maybe_unused]] uint32_t depth, void* context) {
  const auto* fill = static_cast<const supportPinataAStarFillContext_s*>(context);
  const astar::aStarData_s* data = fill->data;
  const float size = fill->size;
  if (astar::aStarDataIsSolid(data, node, fill->surfaces)) {
    return 0;
  }
  const astar::aStarNodeData_s* entry = NodeOf(data, node);
  if (IsOccupied(entry)) {
    return 0;
  }
  return IsTooSmall(entry, size) ? 0 : 1;
}
DETIP_NATIVE(sub_8255FBD8, supportPinataAStarFillIsNodeClear);

// supportPinataAStarNodeAdjustWpForActor(wp, actor, a): supportPinataAStarNodeAdjustWp on wp in place, for the space the
// actor takes; a is passed on as the original leaves it.
uint32_t supportPinataAStarNodeAdjustWpForActor(ml::mlVec* wp, avatar::avatarInst_s* actor, uint32_t a) {
  app::appScene_s* scene = actor->scene;
  const float space = StandSpace(actor);
  return supportPinataAStarNodeAdjustWp(wp, wp, a, scene, space);
}
DETIP_NATIVE(sub_8255FF50, supportPinataAStarNodeAdjustWpForActor);

// supportPinataAStarNodesAreAdjacent(data, node, other): nonzero when the two nodes are connected in one of the eight
// directions. The mask is asked twice, as in the original.
uint32_t supportPinataAStarNodesAreAdjacent(const astar::aStarData_s* aStarData, int32_t node, int32_t other) {
  if (astar::aStarDataPPGetConnectionMaskFromNodeIndices(aStarData, node, other) == 0) {
    return 0;
  }
  const int32_t mask = static_cast<int32_t>(astar::aStarDataPPGetConnectionMaskFromNodeIndices(aStarData, node, other));
  return mask >= 1 && mask <= 8 ? 1u : 0u;
}
DETIP_NATIVE(sub_82560138, supportPinataAStarNodesAreAdjacent);

// supportPinataAStarIsDiagonalNodeBlockedCheckAdjacentNodes(data, node, other, surfaces, size): nonzero unless one of
// the two nodes the diagonal passes (each shared neighbour within 16) can be entered from both ends.
int32_t supportPinataAStarIsDiagonalNodeBlockedCheckAdjacentNodes(const astar::aStarData_s* aStarData, int32_t node, int32_t other, const astar::aStarSurfaceTable_s* surfaces, float size) {
  const ml::mlVec first = NodeOf(aStarData, node)->position;
  const ml::mlVec second = NodeOf(aStarData, other)->position;
  for (uint32_t which = 0; which < 2; ++which) {
    const int32_t shared = supportPinataAStarNodesGetSharedAdjacentNode(aStarData, &first, &second, surfaces, which, kShareRange);
    const int32_t fromNode = supportPinataAStarIsNodeBlocked(aStarData, node, shared, surfaces, size);
    const int32_t fromOther = supportPinataAStarIsNodeBlocked(aStarData, other, shared, surfaces, size);
    if (fromNode == 0 && fromOther == 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_825603C0, supportPinataAStarIsDiagonalNodeBlockedCheckAdjacentNodes);

// supportPinataAStarHasPathingFailedLots(actor): nonzero when at least two of the actor's last twenty path searches (a
// ring of tick stamps, the newest at currentCallIndex) happened within 15 ticks of now.
int32_t supportPinataAStarHasPathingFailedLots(avatar::avatarInst_s* actor) {
  const scene::scenePathObject_s* pathing = actor->_pathObject.pathObject;
  if (pathing == nullptr) {
    return 0;
  }
  const astar::aStarInst_s* inst = pathing->aStarInstance;
  const int32_t newest = inst->currentCallIndex;
  const uint32_t now = astar::GameTicks();
  uint32_t recent = 0;
  int32_t i = newest;
  do {
    if (now - inst->previousCalls[i] <= 15u) {
      if (++recent >= 2) {
        return 1;
      }
    }
    if (--i < 0) {
      i = 19;
    }
  } while (i != newest);
  return 0;
}
DETIP_NATIVE(sub_825604D0, supportPinataAStarHasPathingFailedLots);

// supportPinataAStarConfigureSurfaceCostAll(search, costs, movement, surface, tag, tender, blocked, costly): the cost
// of one surface for a mover: free on blocked surfaces, 20 on costly ones, else by the surface tag's place in its
// class (the movement stats' table): 1 for the first, 10 for the second (free when tender), free for the third,
// unchanged after. Stage 1 names movement and tag "tag" and "kind".
void supportPinataAStarConfigureSurfaceCostAll([[maybe_unused]] astar::aStarInst_s* aStar, float* costs, const void* movement, uint32_t surface, int32_t tag, uint32_t tender, uint32_t blocked, uint32_t costly) {
  const uint32_t index = surface & 0xFFu;
  const uint32_t shift = index & 0x3Fu;
  const uint32_t bit = shift >= 32 ? 0u : 1u << shift;
  if ((bit & blocked) == 0) {
    if ((bit & costly) != 0) {
      costs[index] = kCostBlocked;
      return;
    }
    const uint32_t place = tag == 1 ? 0u : stats::supportPinataTagClassifyGetOffsetFromStartOfClass(static_cast<const uint32_t*>(movement), tag);
    if (place < 1) {
      costs[index] = 1.0f;
      return;
    }
    if (place == 1) {
      costs[index] = tender != 0 ? 0.0f : kCostTender;
      return;
    }
    if (place >= 3) {
      return;
    }
  }
  costs[index] = 0.0f;
}
DETIP_NATIVE(sub_82560540, supportPinataAStarConfigureSurfaceCostAll);

// supportPinataAStarIsNodeBlockedEx(data, node, from, surfaces, size, checkOccupancy): as supportPinataAStarIsNodeBlocked,
// occupants only counted when asked.
int32_t supportPinataAStarIsNodeBlockedEx(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size, uint32_t checkOccupancy) {
  if (from != -1 && !astar::_aStarDataPPAreNodesConnected(aStarData, node, from)) {
    return 1;
  }
  if (astar::aStarDataIsSolid(aStarData, node, surfaces)) {
    return 1;
  }
  if (checkOccupancy != 0 && IsOccupied(NodeOf(aStarData, node))) {
    return 1;
  }
  return IsTooSmall(NodeOf(aStarData, node), size) ? 1 : 0;
}
DETIP_NATIVE(sub_82560628, supportPinataAStarIsNodeBlockedEx);

// supportPinataAStarConvertSurfaceUnitsToNodes(scene, units): how many A* nodes a number of surface units covers: the
// units times the nodes per unit of the garden region 2 (its width in sixteenths, squared, over the A* node count).
uint32_t supportPinataAStarConvertSurfaceUnitsToNodes(app::appScene_s* scene, uint32_t units) {
  scene::sceneRegionWorkspace_s* regions = &garden::gardenMainGetScene(GardenOf(scene))->region;
  ml::mlVec min;
  ml::mlVec max;
  scene::sceneRegionGetBoundingBoxXZ(regions, kRegionGardenSurface, &min, &max);
  const astar::aStarData_s* data = scene->aStar.data;
  const float width = max.x - min.x;
  const float count = static_cast<float>(units);
  const float nodes = static_cast<float>(data->numberOfNodes);
  const float cells = width * kUnitsPerNode;
  const float area = cells * cells;
  const uint32_t areaCells = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(area));
  const float areaFloat = static_cast<float>(areaCells);
  const float perUnit = nodes / areaFloat;
  return static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(perUnit * count));
}
DETIP_NATIVE(sub_82560300, supportPinataAStarConvertSurfaceUnitsToNodes);

// supportPinataAStarApplySurfaceCostlyTransitions(search): every costly surface transition marked both ways in the
// search's transition table, and its transition cost set to 30.
void supportPinataAStarApplySurfaceCostlyTransitions(astar::aStarInst_s* aStar) {
  astar::aStarSurfaceTable_s* surfaces = &aStar->surfaces;
  for (const SurfacePair& pair : kCostlyTransitions) {
    MarkTransition(surfaces, pair.from, pair.to);
    MarkTransition(surfaces, pair.to, pair.from);
    surfaces->transitionCost = kTransitionCost;
  }
}
DETIP_NATIVE(sub_8255F970, supportPinataAStarApplySurfaceCostlyTransitions);

// meAddAllGatesToActorIgnoreList(actor, inRangeOnly, range): every gate of the garden (within range of the actor when
// asked) whose juice lets it affect the A* graph added to the mind's path ignore list, unless the mind already knows
// it with reason 7 or 8.
void meAddAllGatesToActorIgnoreList(avatar::avatarInst_s* actor, uint32_t inRangeOnly, float range) {
  const float rangeSquared = range * range;
  app::appScene_s* scene = actor->scene;
  entity::entityMindPinataAnimalInst_s* mind = AnimalMindOf(MindOf(actor));
  const scene::scenePinataFenceGatesWorkspace_s* workspace = garden::gardenMainGetFenceGates(GardenOf(scene));
  ds::dsLinkedListNode_s* gates = workspace->gateListSentinel.nextPtr;
  while (gates != nullptr) {
    const auto* unit = reinterpret_cast<const scene::scenePinataFenceGatesUnit_s*>(gates);
    bool add = true;
    if (inRangeOnly != 0) {
      ml::mlVec mine;
      ml::mlVec theirs;
      avatar::avatarPosGet(actor, &mine);
      avatar::avatarPosGet(unit->avatar, &theirs);
      const float distanceSquared = DistanceSq(mine, theirs);
      add = !(distanceSquared > rangeSquared);
    }
    if (add) {
      const ds::dsList2_s& known = mind->_gates.gateList;
      for (const uint8_t* entry = known.base; entry < known.top.get(); entry += sizeof(entity::entityMindPinataAnimalGateInst_s)) {
        const auto* gate = reinterpret_cast<const entity::entityMindPinataAnimalGateInst_s*>(entry);
        if (gate->gate == unit->avatar) {
          if (gate->state >= kGateReasonFirstKept && gate->state <= kGateReasonLastKept) {
            add = false;
          }
          break;
        }
      }
    }
    if (add) {
      avatar::avatarInst_s* gate = unit->avatar;
      const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(gate);
      if (juice != nullptr && juice->isAffectingAStar != 0) {
        // dsList2Insert, inlined: grown by its alloc size when full.
        ds::dsList2_s* list = &mind->_pathIgnore.list;
        if (list->top == list->max) {
          ds::meRealloc(list, list->allocSize);
        }
        uint8_t* top = list->top;
        list->listSize = static_cast<uint16_t>(list->listSize + 1);
        list->top = top + list->blockSize;
        auto* block = reinterpret_cast<supportPinataPathIgnoreUnit_s*>(top);
        block->avatar = gate;
        block->reason = 0;
      }
    }
    gates = gates->nextPtr;
  }
}
DETIP_NATIVE(sub_8255FFD8, meAddAllGatesToActorIgnoreList);

// supportPinataAStarNodesGetSharedAdjacentNode(data, posA, posB, surfaces, which, range): the node 16 from posA, an
// eighth of a turn to one side (which) of the way to posB (or to twice as far past it when the two are on different
// layers). surfaces and range are unused.
int32_t supportPinataAStarNodesGetSharedAdjacentNode(const astar::aStarData_s* aStarData, const ml::mlVec* posA, const ml::mlVec* posB, [[maybe_unused]] const astar::aStarSurfaceTable_s* surfaces, uint32_t which, [[maybe_unused]] float range) {
  const auto* grid = reinterpret_cast<const astar::aStarDataPP_s*>(aStarData);
  int32_t nodeA = -1;
  int32_t nodeB = -1;
  astar::aStarDataPPGetClosestNodeToPosition(aStarData, posA, &nodeA);
  astar::aStarDataPPGetClosestNodeToPosition(aStarData, posB, &nodeB);
  const int32_t layerSplit = grid->numberOfNodesBase;
  const uint32_t layerA = nodeA < layerSplit ? 1u : 2u;
  const uint32_t layerB = nodeB < layerSplit ? 1u : 2u;
  const ml::mlVec way = (*posB - *posA) * (layerA == layerB ? 1.0f : 2.0f);
  ml::mlVec dir = way * ml::mlFastInvSqrt(LengthSq(way));
  float yaw = 0.0f;
  // The yaw lands where the original keeps node B's index; a failed yaw leaves its bits there.
  std::memcpy(&yaw, &nodeB, sizeof(yaw));
  ml::mlVecGetYaw(&dir, &yaw);
  const float turn = which != 0 ? kQuarterTurn : kMinusQuarterTurn;
  dir = *posA;
  ml::mlVecMeAddYawDist(&dir, turn + yaw, kShareRange);
  int32_t shared = 0;
  std::memcpy(&shared, &yaw, sizeof(shared));
  astar::aStarDataPPGetClosestNodeToPosition(aStarData, &dir, &shared);
  return shared;
}
DETIP_NATIVE(sub_82560190, supportPinataAStarNodesGetSharedAdjacentNode);

// supportPinataAStarNodeAdjustWp(out, wp, a, scene, radius): wp pushed off the centre of its A* node (when inside the
// garden's walkable region and not already on it) out of a fence: wp moved toward each of the four directions that
// face away from the node, at most twice, and pushed out of the fence there; when a fence panel blocks the pushed
// point, out is the node's centre and 1 is returned. Otherwise 0, out untouched. a and radius are not read.
uint32_t supportPinataAStarNodeAdjustWp(ml::mlVec* out, const ml::mlVec* wp, [[maybe_unused]] uint32_t a, app::appScene_s* scene, [[maybe_unused]] float radius) {
  const ml::mlVec place = *wp;
  ml::mlVec pos = place;
  garden::gardenMain_s* garden = GardenOf(scene);
  const scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(garden);
  if (garden::gardenRegionContainsPosition(&garden::gardenMainGetScene(garden)->region, &pos, kRegionGardenWalkable) == 0) {
    return 0;
  }
  const auto* grid = reinterpret_cast<const astar::aStarDataPP_s*>(scene->aStar.data.get());
  const int32_t width = grid->numberOfNodesBaseX;
  int32_t column = 0;
  int32_t row = 0;
  astar::meGetClosestNodeToPositionOnLayer(&pos, grid->nodeSize, grid->minBaseX, grid->minBaseZ, width, grid->numberOfNodesBaseZ, &column, &row);
  const astar::aStarNodeData_s* node = NodeOf(&grid->data, width * row + column);
  const ml::mlVec centre = node->position;
  if (ml::mlVecIsNearlyEqual(&centre, &pos, kNearlyEqual)) {
    return 0;
  }
  const float dx = place.x - centre.x;
  const float dz = place.z - centre.z;
  uint32_t pushes = 0;
  for (uint32_t i = 0; i < kAdjustDirectionCount; ++i) {
    if (pushes >= 2) {
      return 0;
    }
    const ml::mlVec& direction = kAdjustDirections[i];
    const float facing = direction.x * dx + direction.z * dz + direction.y * 0.0f;
    if (!(facing > 0.0f)) {
      continue;
    }
    pos = place;
    ++pushes;
    const uint32_t side = (i + 1) % 4;
    // The side stage 1 passes again after it is a register the function never reads.
    supportPinataFencePushOutWp(garden, &pos, side);
    const uint32_t here = scene::scenePinataFencePanelsGetPanelsHere(panels, &pos, side);
    if ((here & kFencePanelsBlocking) != 0) {
      *out = centre;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825773B0, supportPinataAStarNodeAdjustWp);

// supportPinataAStarIsWpSafeForActorX(actor, wp, anywhere): nonzero when the actor can stand at wp: on an A* node (its
// space capped at 8 off the garden's walkable region), inside that region unless anywhere is set, it is an animal, it
// has not come to rest yet or it is wild, not to be pushed off its node, with room on the node, and free of solid
// ground for its footprint and its search's surfaces.
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* wp, uint32_t anywhere) {
  app::appScene_s* scene = actor->scene;
  const actor::actorStrategyInst_s* strategy = StrategyOf(actor);
  scene::sceneAStarWorkspace_s* list = &scene->aStar;
  float space = StandSpace(actor);
  const astar::aStarData_s* data = scene->aStar.data;
  garden::gardenMain_s* garden = GardenOf(scene);
  const astar::aStarSurfaceTable_s* surfaces = &actor->_pathObject.pathObject->aStarInstance->surfaces;
  int32_t nodeIndex = 0;
  if (data == nullptr) {
    return 0;
  }
  if (!astar::aStarDataPPGetClosestNodeToPosition(data, wp, &nodeIndex) || nodeIndex == -1) {
    return 0;
  }
  scene::sceneRegionWorkspace_s* regions = &garden::gardenMainGetScene(garden)->region;
  if (garden::gardenRegionContainsPosition(regions, wp, kRegionGardenWalkable) == 0) {
    space = std::min(space, kOffRegionSpace);
  }
  const uint32_t tagClass = actor->_pinata.tagClass;
  if (anywhere == 0 && tagClass != kTagClassAnimal) {
    const uint32_t strategyId = strategy->strategyId;
    const bool wild = strategyId == kStrategyWildRoam ? BodyFlag(BodyOf(actor), kBodyFlagTamed) == 0 : strategyId == kStrategyWild;
    bool unsettled = false;
    if (tagClass == 0) {
      actor::actorBodyInst_s* body = BodyOf(actor);
      unsettled = body != nullptr && BodyFlag(body, kBodyFlagSettled) == 0;
    }
    if (!unsettled && garden::gardenRegionContainsPosition(regions, wp, kRegionGardenWalkable) == 0 && !wild) {
      return 0;
    }
  }
  ml::mlVec adjusted;
  if (supportPinataAStarNodeAdjustWp(&adjusted, wp, 0u, scene, 0.0f) != 0) {
    return 0;
  }
  astar::aStarDataPPGetClosestNodeToPosition(data, wp, &nodeIndex);
  const astar::aStarNodeData_s* node = NodeOf(data, nodeIndex);
  const ml::mlVec flat{wp->x, 0.0f, wp->z};
  adjusted = {node->position.x, 0.0f, node->position.z};
  const bool centred = ml::mlVecIsNearlyEqual(&flat, &adjusted, kNearlyEqual);
  const float freeSpace = node->freeSpaceRadius;
  if (freeSpace != 0.0f && space > freeSpace) {
    return 0;
  }
  if (centred) {
    if (scene::sceneAStarIsPositionNoneSolid(list, wp, surfaces) != 0) {
      return 1;
    }
    // Retail quirk: the check is made again without the surface table and its answer dropped.
    scene::sceneAStarIsPositionNoneSolid(list, wp, nullptr);
    return 0;
  }
  if (scene::sceneAStarIsPositionRadiusNoneSolid(list, wp, pinataactor::BodySize(BodyOf(actor)), nullptr) == 0) {
    return 0;
  }
  return scene::sceneAStarIsPositionNoneSolid(list, wp, surfaces) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8255FC70, supportPinataAStarIsWpSafeForActorX);

// supportPinataAStarBuildPathToActor(inst, actor, target): the A* path from the actor to the target. A path made for
// the same two nodes that is still clear is kept, its ends moved to the two positions, and returned. Otherwise both
// leave the A* graph (the target node's occupants and solid count cleared meanwhile), the search is started again or
// carried on, and both return to the graph; a finished search that found a path generates it, else null.
ds::dsList_s* supportPinataAStarBuildPathToActor(astar::aStarInst_s* inst, avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  ml::mlVec from;
  ml::mlVec to;
  int32_t nodeIndex = 0;
  app::appScene_s* scene = actor->scene;
  avatar::avatarPosGet(actor, &from);
  avatar::avatarPosGet(target, &to);
  astar::aStarData_s* data = inst->data;
  const int32_t fromNode = ClosestNode(scene->aStar.data, &from, &nodeIndex);
  const int32_t toNode = ClosestNode(scene->aStar.data, &to, &nodeIndex);
  const bool sameFrom = inst->currentNode == fromNode;
  const bool sameTo = inst->destinationNode == toNode;
  if (inst->path != nullptr && sameFrom && sameTo && astar::aStarPathIsStillClear(inst->path, inst)) {
    // The kept path's first point and its last: x and z of each.
    ds::dsList_s* kept = inst->path;
    auto* first = reinterpret_cast<astar::aStarPathUnit_s*>(kept->base.get());
    first->position.x = from.x;
    first->position.z = from.z;
    auto* last = reinterpret_cast<astar::aStarPathUnit_s*>(kept->top.get()) - 1;
    last->position.x = to.x;
    last->position.z = to.z;
    return kept;
  }

  actor::actorInstAStarUnregister(actor);
  actor::actorInstAStarUnregister(target);
  astar::aStarNodeData_s* toEntry = NodeOf(data, toNode);
  const uint16_t flags = toEntry->flags;
  toEntry->flags = static_cast<uint16_t>(flags & kNodeLowFlags);
  toEntry->flags = static_cast<uint16_t>(toEntry->flags & ~kNodeSolidCountMask);

  const auto restart = [&] {
    astar::aStarInstReset(inst);
    inst->currentNode = fromNode;
    inst->destinationNode = toNode;
    inst->status = kInstStateCalculating;
  };
  const auto calculate = [&] {
    astar::aStarInstCalculatePath(inst, nullptr, 0xFFFFFFFFu, &from, &to, actor->_timer.secs, 0.0f);
  };
  switch (inst->status) {
    case kInstStateIdle:
    case kInstStateDone:
      restart();
      calculate();
      break;
    case kInstStateCalculating:
    case kInstStateContinuing:
      if (sameFrom && sameTo) {
        calculate();
      } else {
        restart();
      }
      break;
    default:
      break;
  }

  const uint32_t occupants = static_cast<uint32_t>(flags) >> astar::kNodeOccupancyCountShift;
  toEntry->flags = static_cast<uint16_t>((occupants << astar::kNodeOccupancyCountShift) | (toEntry->flags & kNodeLowFlags));
  const uint32_t solid = (static_cast<uint32_t>(flags) >> astar::kNodeSolidCountShift) & 0xFu;
  toEntry->flags = static_cast<uint16_t>(((solid << astar::kNodeSolidCountShift) & kNodeSolidCountMask) | (toEntry->flags & ~kNodeSolidCountMask));
  for (avatar::avatarInst_s* avatar : {actor, target}) {
    scene::scenePathObject_s* pathing = avatar->_pathObject.pathObject;
    if (pathing != nullptr) {
      scene::scenePathObjectAStarRegister(pathing);
      scene::scenePathObjectSetExtraCostZone(pathing);
    }
  }
  if (inst->status == kInstStateDone && inst->valid != 0) {
    return astar::aStarInstGeneratePath(inst, &from, &to);
  }
  return nullptr;
}
DETIP_NATIVE(sub_8255F040, supportPinataAStarBuildPathToActor);

// Native only: supportPinataAStarFillIsNodeClear handed to the serialise module, which saves the fill callbacks by
// their guest address.
void supportPinataAStarSerialiseInstall() {
  serialise::serialiseFunctionAddressInstall(kFillIsNodeClearAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&supportPinataAStarFillIsNodeClear));
}

}  // namespace detip::native::support

// scene_astar_preprocess, native: the passes that touch up a scene's A* graph once it is built (scene_astar_init.cpp
// runs them as the passes switches ask): costly outer nodes, the edges of solid areas opened up, isolated nodes made
// solid, and connections broken where the floor steps or bends too much, or where the background model says so.

#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/db/db_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/hit/hit_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_astar_pending.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

using astar::aStarData_s;
using astar::aStarDataGetNodeSuccessorContextIn_s;
using astar::aStarDataPP_s;
using astar::aStarNodeData_s;
using ml::mlVec;

constexpr float kOutermostCost = 2.0f;                                          // 0x820E6F80: the extra cost scale of the outer nodes
constexpr float kEdgeCost = 3.0f;                                               // 0x8212B3DC: the extra cost scale of a node opened up
constexpr float kProbeHeight = 2.0f;                                            // 0x820E6F80: how far above and below a node the floor probe runs
constexpr float kStepHeight = 12.0f;                                            // 0x821613F4: a step below this always connects
constexpr float kNormalToleranceLow = std::bit_cast<float>(0xBC23D70Au);   // 0x82161184: -0.01
constexpr float kNormalToleranceHigh = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01
constexpr float kLevelNormalY = std::bit_cast<float>(0x3F666666u);         // 0x82048198: 0.9, a floor below this slopes

// The solid count of a node's flags (bits 3 to 6).
constexpr uint32_t kSolidMask = 0x78;

// The eight neighbours in a layer, by direction (x, z): a copy of the path finder's table at 0x8210A0F0.
struct DirectionOffset {
  int32_t x;
  int32_t z;
};
constexpr DirectionOffset kDirectionOffsets[] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}, {-1, 1}, {1, 1}, {-1, -1}, {1, -1}};

// The hit test the floor probe asks for.
constexpr uint32_t kHitMaskFloor = 12;

// The direction index at and after which a successor lies on a diagonal: an open node whose only open neighbour lies
// there is isolated (the iterator has moved one past the successor it returned).
constexpr int32_t kFirstDiagonalIterator = 5;

// The successor query of the passes: every direction of a node, nothing excluded but what allowSolid and allowOccupied
// say.
aStarDataGetNodeSuccessorContextIn_s StartQuery(const aStarData_s* data, uint32_t allowBlocked) {
  aStarDataGetNodeSuccessorContextIn_s query{};
  query.data = data;
  query.node = 0;
  query.checkConnectivity = 0;
  query.allowSolid = allowBlocked;
  query.extraCostSolid = 0;
  query.excludeDiagonalsAcrossSolid = 0;
  query.allowOccupied = allowBlocked;
  query.surfacesAffectedBy = 0xFFFFFFFFu;
  query.surfaceTable = nullptr;
  query.queryInfo = nullptr;
  query.requiresFreeSpaceTest = 0;
  query.freeSpaceRadius = 0.0f;
  query.isSurfaceTransitionCostEnabled = 0;
  return query;
}

// The successor walk of a query's node: the iterator (the direction to look in next) starts at 0, and each step gives
// the next successor's index; false when there are no more.
struct SuccessorWalk {
  int32_t iterator = 0;
  int32_t successor = 0;
  float cost = 0.0f;

  bool Next(const aStarDataGetNodeSuccessorContextIn_s* query) {
    return astar::aStarDataPPGetNodeSuccessor(query, &cost, &successor, &iterator) != nullptr;
  }
};

// The first hit of a locked workspace's first contact, which a hit test that hit leaves there.
const hit::HitResult_s* FirstHit(const sceneObjHitWorkspace_s* hits) {
  return reinterpret_cast<const hit::HitResult_s*>(hits->contacts[0].hitResultList->base.get());
}

bool IsSolid(const aStarNodeData_s* entry) {
  return (entry->flags & kSolidMask) != 0;
}

const aStarDataPP_s* PP(const aStarData_s* data) {
  return reinterpret_cast<const aStarDataPP_s*>(data);
}

// The direction bit a step of (dx, dz) between two nodes of a layer takes in a connection mask; 0 for none.
uint8_t DirectionBit(int32_t dx, int32_t dz) {
  for (uint32_t direction = 0; direction < std::size(kDirectionOffsets); ++direction) {
    if (kDirectionOffsets[direction].x == dx && kDirectionOffsets[direction].z == dz) {
      return static_cast<uint8_t>(1u << direction);
    }
  }
  return 0;
}

}  // namespace

// meIncreaseOutermostCost(data): the solid nodes' open neighbours, and every node on the border of the base grid (or
// past it, the overlay layer's nodes with an index beyond the base rows), cost twice as much to cross.
void meIncreaseOutermostCost(aStarData_s* data) {
  aStarDataGetNodeSuccessorContextIn_s query = StartQuery(data, 1);
  const int32_t count = data->numberOfNodes;
  for (int32_t node = 0; node < count; ++node) {
    aStarNodeData_s* entry = astar::Node(data, node);
    if (!IsSolid(entry)) {
      query.node = node;
      SuccessorWalk walk;
      while (walk.Next(&query)) {
        if (IsSolid(astar::Node(data, walk.successor))) {
          entry->extraCostScale = kOutermostCost;
          break;
        }
      }
    }
    // Retail traps when the base grid has no width; a grid always has one.
    const int32_t baseX = PP(data)->numberOfNodesBaseX;
    const int32_t x = node % baseX;
    const int32_t z = node / baseX;
    if (x > 0 && x < baseX - 1 && z > 0 && z < PP(data)->numberOfNodesBaseZ - 1) {
      continue;
    }
    astar::Node(data, node)->extraCostScale = kOutermostCost;
  }
}
DETIP_NATIVE(sub_8225B470, meIncreaseOutermostCost);

// meExtendEdges(data, floorFailureArray): the solid nodes next to an open one become open (their solid count cleared)
// at three times the cost, unless the floor failure bit array marks them; the open neighbours are judged on a copy
// taken first, so the opening does not spread. Nothing without a bit array.
void meExtendEdges(aStarData_s* data, const ds::dsBitArray_s* floorFailureArray) {
  const int32_t count = data->numberOfNodes;
  aStarData_s* copy = astar::aStarDataClone(data);
  aStarDataGetNodeSuccessorContextIn_s query = StartQuery(copy, 1);
  for (int32_t node = 0; node < count; ++node) {
    if (!IsSolid(astar::Node(copy, node)) || floorFailureArray == nullptr) {
      continue;
    }
    const uint8_t* bits = floorFailureArray->base;
    if ((bits[static_cast<uint32_t>(node) >> 3] & (1u << (node & 7))) != 0) {
      continue;
    }
    query.node = node;
    SuccessorWalk walk;
    while (walk.Next(&query)) {
      if (!IsSolid(astar::Node(copy, walk.successor))) {
        aStarNodeData_s* entry = astar::Node(data, node);
        entry->flags = static_cast<uint16_t>(entry->flags & ~kSolidMask);
        astar::Node(data, node)->extraCostScale = kEdgeCost;
        break;
      }
    }
  }
  if (copy->virtualFns.freeFn) {
    copy->virtualFns.freeFn(copy);
  }
  gl::glMemFree(copy);
}
DETIP_NATIVE(sub_8225B5F8, meExtendEdges);

// meSolidifyIsolatedNodes(data): an open node with no open, unoccupied neighbour, or whose only one lies in a diagonal
// direction, gains one solid count.
void meSolidifyIsolatedNodes(aStarData_s* data) {
  aStarDataGetNodeSuccessorContextIn_s query = StartQuery(data, 0);
  const int32_t count = data->numberOfNodes;
  for (int32_t node = 0; node < count; ++node) {
    aStarNodeData_s* entry = astar::Node(data, node);
    if (IsSolid(entry)) {
      continue;
    }
    query.node = node;
    SuccessorWalk walk;
    if (walk.Next(&query) && (walk.iterator < kFirstDiagonalIterator || walk.Next(&query))) {
      continue;
    }
    const uint32_t old = entry->flags;
    entry->flags = static_cast<uint16_t>((old & ~kSolidMask) | (((old & ~7u) + 8u) & kSolidMask));
  }
}
DETIP_NATIVE(sub_8225B788, meSolidifyIsolatedNodes);

// meBreakConnectionsByHeight(aStarWorkspace, data): each node's connection mask is rebuilt: a neighbour connects when
// the floor steps less than 12 between them, or, on a ramp, when both floors have a normal, the two normals differ by
// no more than 0.01 on each axis and the node's floor slopes (its normal's y below 0.9).
void meBreakConnectionsByHeight(sceneAStarWorkspace_s* aStarWorkspace, aStarData_s* data) {
  aStarDataGetNodeSuccessorContextIn_s query = StartQuery(data, 1);
  const int32_t count = data->numberOfNodes;
  mlVec nodeNormal = {0.0f, 0.0f, 0.0f};
  mlVec successorNormal = {0.0f, 0.0f, 0.0f};
  for (int32_t node = 0; node < count; ++node) {
    SuccessorWalk walk;
    query.node = node;
    uint8_t mask = 0;
    const mlVec nodePosition = astar::Node(data, node)->position;
    const bool nodeHasFloor = meGetFloorNormal(aStarWorkspace, &nodePosition, &nodeNormal) != 0;
    while (walk.Next(&query)) {
      const mlVec successorPosition = astar::Node(data, walk.successor)->position;
      const bool successorHasFloor = meGetFloorNormal(aStarWorkspace, &successorPosition, &successorNormal) != 0;
      bool connects = std::fabs(successorPosition.y - nodePosition.y) < kStepHeight;
      if (!connects && nodeHasFloor && successorHasFloor) {
        const mlVec change = nodeNormal - successorNormal;
        const auto within = [](float d) { return !(d < kNormalToleranceLow) && !(d > kNormalToleranceHigh); };
        connects = within(change.x) && within(change.y) && within(change.z) && nodeNormal.y < kLevelNormalY;
      }
      if (connects) {
        const uint32_t direction = static_cast<uint32_t>(walk.iterator) - 1u;
        const uint32_t bit = (direction & 0x20u) != 0 ? 0u : (1u << (direction & 0x1Fu));
        mask = static_cast<uint8_t>(mask | bit);
      }
    }
    astar::Node(data, node)->connectionMask = mask;
  }
}
DETIP_NATIVE(sub_8225B880, meBreakConnectionsByHeight);

// meGetFloorNormal(aStarWorkspace, position, normal): the floor's normal under position, probed from 2 above to 2
// below; 0 when the probe hits nothing.
int32_t meGetFloorNormal(const sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, mlVec* normal) {
  const mlVec from = {position->x, position->y + kProbeHeight, position->z};
  mlVec to = {position->x, position->y - kProbeHeight, position->z};
  sceneObjHitWorkspace_s* hits = sceneObjHitLock(&aStarWorkspace->scene->objhit);
  int32_t found = 0;
  if (sceneObjHitTestMovingPoint(hits, &from, &to, kHitMaskFloor, 0) == 1) {
    const hit::HitResult_s* hit = FirstHit(hits);
    *normal = hit->normal;
    found = 1;
  }
  // sceneObjHitUnlock, inlined.
  sceneObjHitUnlock(hits);
  return found;
}
DETIP_NATIVE(sub_8225BAA0, meGetFloorNormal);

// meBreakConnections(data, breakConnection): the background model's list of node pairs to keep apart: each node of a
// pair loses the direction bit toward the other. Both masks are read before either is written, as retail does.
void meBreakConnections(aStarData_s* data, const db::dbAStarBreakConnection_s* breakConnection) {
  const int32_t count = breakConnection->count;
  for (int32_t i = 0; i < count; ++i) {
    const int32_t a = breakConnection->pairs[i].a;
    const int32_t b = breakConnection->pairs[i].b;
    // Retail traps when the base grid has no width; a grid always has one.
    const int32_t baseX = PP(data)->numberOfNodesBaseX;
    const uint8_t maskA = astar::Node(data, a)->connectionMask;
    const uint8_t maskB = astar::Node(data, b)->connectionMask;
    const int32_t ax = a % baseX;
    const int32_t az = a / baseX;
    const int32_t bx = b % baseX;
    const int32_t bz = b / baseX;
    const uint8_t bitA = DirectionBit(bx - ax, bz - az);
    const uint8_t bitB = DirectionBit(ax - bx, az - bz);
    astar::Node(data, a)->connectionMask = static_cast<uint8_t>(maskA & ~bitA);
    astar::Node(data, b)->connectionMask = static_cast<uint8_t>(maskB & ~bitB);
  }
}
DETIP_NATIVE(sub_8225BB80, meBreakConnections);

}  // namespace detip::native::scene

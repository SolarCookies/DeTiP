// imap_data_cell_passability, native: how a cell of the influence map is crossed: the A* nodes at the cell's sides,
// their state kept and put back around a trial path search, and the trial searches themselves, which give each side
// of a cell a passability between 0 (blocked) and 1 (open).
//
// The original passes several of these functions' arguments in stack slots and reuses its frame's words for more than
// one thing (the boundary's corners in the start and end list words, the trial's counts in the list words); here each
// is its own parameter or local. Registers and slots a function never reads are left out.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::imap {

namespace {

using astar::aStarData_s;
using astar::aStarNodeData_s;
using astar::aStarNodeList_s;

constexpr float kEntryMargin = 16.0f;     // 0x8200843C: how far the box of a side reaches into and out of the cell
constexpr float kOneCost = 1.0f;          // 0x8215C734: the least cost a restored node may have
constexpr float kSideInset = 8.0f;        // 0x82152408: how far inside the box the start and end lines run
constexpr float kZeroCost = 0.0f;         // 0x8215C724
constexpr float kSideStart = 24.0f;       // 0x821611D8: where the side lines of the boundary start, a cell in
constexpr float kNarrowScale = 1.0f / 256.0f;  // 0x82161444: how much the box's area adds to the cost of the best path

constexpr int32_t kNoNode = -1;
constexpr uint32_t kSides = 4;
constexpr uint32_t kTrialLayer = 1;  // the layer the boundary list is registered on

// The occupancy count bits of a node's flags, which block it.
constexpr uint32_t kNodeBlocked = 0xF800;

// The node of entry `index` of a node list (2 byte units, the node above the partial bit).
int32_t ListNode(const aStarNodeList_s* list, int32_t index) {
  const uint16_t unit = *reinterpret_cast<const uint16_t*>(list->nodeList.base.get() + static_cast<int32_t>(list->nodeList.blockSize) * index);
  return unit >> astar::kNodeListUnitNodeShift;
}

uint32_t ListCount(const aStarNodeList_s* list) {
  return list->nodeList.listSize;
}

// A node appended to a node list (dsList2Insert inlined).
void AddNode(aStarNodeList_s* list, int32_t node) {
  uint16_t* const unit = static_cast<uint16_t*>(ds::dsList2Insert(&list->nodeList));
  *unit = static_cast<uint16_t>((static_cast<uint32_t>(node) << astar::kNodeListUnitNodeShift) & 0xFFFEu);
}

// Whether a node's flags leave it open.
bool NodeOpen(const aStarNodeData_s* node) {
  return (static_cast<uint32_t>(node->flags) & kNodeBlocked) == 0;
}

// A node list destructed and freed.
void FreeList(aStarNodeList_s* list) {
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
}

// The moves of a start node a side leaves as they are: those toward the cell (into it across the side); the rest are
// all allowed.
uint32_t SideKeptMoves(uint32_t side) {
  switch (side) {
    case 0:
      return 0xA2;  // east, north east and south east
    case 1:
      return 0x51;  // west, north west and south west
    case 2:
      return 0x34;  // north, north west and north east
    case 3:
      return 0xC8;  // south, south west and south east
    default:
      return 0;
  }
}

// The lists a passability trial made, unregistered and freed, and the node list it was given freed and cleared.
void ReleaseTrial(aStarNodeList_s* boundary, aStarNodeList_s* startNodes, aStarNodeList_s* endNodes, aStarNodeList_s** nodesHolder) {
  scene::sceneAStarListUnregister(boundary, kTrialLayer);
  FreeList(startNodes);
  FreeList(endNodes);
  FreeList(boundary);
  FreeList(*nodesHolder);
  *nodesHolder = nullptr;
}

}  // namespace

// imapDataCellPassability_meGetStartEndNodes(start, end, min, max, side, aStar): two node lists made, then along the
// box's x (sides 2 and 3) or z (sides 0 and 1) in steps of 16, the nodes closest to a point on the start line (just
// inside min) and on the end line (just inside max) listed, the two points closing in until they pass. A closest node
// of 0 is not listed.
void imapDataCellPassability_meGetStartEndNodes(aStarNodeList_s** start, aStarNodeList_s** end, const mlVec* min, const mlVec* max, uint32_t side, aStarData_s* aStar) {
  aStarNodeList_s* const startList = astar::aStarNodeListAlloc(aStar);
  *start = startList;
  aStarNodeList_s* const endList = astar::aStarNodeListAlloc(aStar);
  *end = endList;
  mlVec from{min->x + kSideInset, min->y, min->z + kSideInset};
  mlVec to{max->x - kSideInset, max->y, max->z - kSideInset};
  const bool alongX = static_cast<int32_t>(side) == 2 || static_cast<int32_t>(side) == 3;
  float& fromAxis = alongX ? from.x : from.z;
  float& toAxis = alongX ? to.x : to.z;
  const float limit = alongX ? max->x : max->z;
  if (!(fromAxis < limit)) {
    return;
  }
  while (true) {
    int32_t startNode = kNoNode;
    int32_t endNode = kNoNode;
    astar::aStarDataPPGetClosestNodeToPosition(aStar, &from, &startNode);
    astar::aStarDataPPGetClosestNodeToPosition(aStar, &to, &endNode);
    if (startNode > 0) {
      AddNode(startList, startNode);
    }
    if (endNode > 0) {
      AddNode(endList, endNode);
    }
    const float next = fromAxis + kEntryMargin;
    const float closer = toAxis - kEntryMargin;
    fromAxis = next;
    toAxis = closer;
    if (!(next < limit)) {
      return;
    }
  }
}
DETIP_NATIVE(sub_824F2908, imapDataCellPassability_meGetStartEndNodes);

// imapDataCellPassability_meGrabPermissableEntryAStarNodes(out, min, max, cellData, coords, centre, side, margin,
// scene): the cell's box made a slab 32 deep across the side (0 low x, 1 high x, 2 low z, 3 high z), and the A* nodes
// inside it listed into out. The centre and margin are not read.
void imapDataCellPassability_meGrabPermissableEntryAStarNodes(aStarNodeList_s** out, mlVec* min, mlVec* max, const imapData_s* cellData, const imapCoord_s* coords, const mlVec* centre, uint32_t side, float margin, app::appScene_s* scene) {
  mlVec cellMin;
  mlVec cellMax;
  imapDataCellGetMinMaxWp(cellData, &cellMin, &cellMax, coords);
  *min = cellMin;
  *max = cellMax;
  if (side <= 3) {
    switch (side) {
      case 0:
        max->x = cellMin.x;
        min->x -= kEntryMargin;
        max->x += kEntryMargin;
        break;
      case 1:
        min->x = cellMax.x - kEntryMargin;
        max->x += kEntryMargin;
        break;
      case 2:
        max->z = cellMin.z;
        min->z -= kEntryMargin;
        max->z += kEntryMargin;
        break;
      default:
        min->z = cellMax.z - kEntryMargin;
        max->z += kEntryMargin;
        break;
    }
  }
  *out = scene::sceneAStarListGrabNodesBox(app::appSceneGetAStar(scene), min, max);
}
DETIP_NATIVE(sub_824F2AD0, imapDataCellPassability_meGrabPermissableEntryAStarNodes);

// mePreserveNodesInList(preserved, nodes, aStar): a new list of the state of every node in the node list (its
// connection mask, extra cost scale, occupancy and solid counts), to put back after a trial search.
void mePreserveNodesInList(Ptr<ds::dsList_s>* preserved, const aStarNodeList_s* nodes, const aStarData_s* aStar) {
  const uint32_t count = ListCount(nodes);
  *preserved = ds::dsListAllocX(sizeof(preservedNodeInstData_s), static_cast<int32_t>(count));
  for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
    const int32_t node = ListNode(nodes, i);
    preservedNodeInstData_s* const block = static_cast<preservedNodeInstData_s*>(ds::dsListInsert(preserved));
    const aStarNodeData_s* nodeData = astar::Node(aStar, node);
    block->node = node;
    block->connectionMask = nodeData->connectionMask;
    block->extraCostScale = nodeData->extraCostScale;
    block->occupancyCount = static_cast<uint32_t>(nodeData->flags) >> 11;
    block->solidCount = (static_cast<uint32_t>(nodeData->flags) >> 3) & 0xF;
  }
}
DETIP_NATIVE(sub_824F38B0, mePreserveNodesInList);

// meRestoreNodesInList(preserved, aStar): every preserved node's state put back (its cost at least 1).
void meRestoreNodesInList(const ds::dsList_s* preserved, const aStarData_s* aStar) {
  const uint32_t count = preserved->listSize;
  for (uint32_t i = 0; i < count; ++i) {
    const preservedNodeInstData_s* block = Block<preservedNodeInstData_s>(preserved, i);
    aStarNodeData_s* const nodeData = astar::Node(aStar, block->node);
    nodeData->connectionMask = block->connectionMask;
    const float cost = block->extraCostScale;
    nodeData->extraCostScale = cost;
    if (cost < kOneCost) {
      nodeData->extraCostScale = kOneCost;
    }
    nodeData->flags = static_cast<uint16_t>(((block->occupancyCount << 11) & 0xF800u) | (static_cast<uint32_t>(nodeData->flags) & 0x07FFu));
    nodeData->flags = static_cast<uint16_t>(((block->solidCount << 3) & 0x78u) | (static_cast<uint32_t>(nodeData->flags) & ~0x78u));
  }
}
DETIP_NATIVE(sub_824F39F0, meRestoreNodesInList);

// meMeEnsureStartNodesAreUnrestricted(aStarData, nodes, side): every node of the list opened for a trial search from
// the side: all its moves but those into the cell allowed (those kept as they are), its occupancy cleared and its cost
// 1.
void meMeEnsureStartNodesAreUnrestricted(const aStarData_s* aStarData, const aStarNodeList_s* nodes, uint32_t side) {
  const uint32_t kept = SideKeptMoves(side);
  const int32_t count = static_cast<int32_t>(ListCount(nodes));
  for (int32_t i = 0; i < count; ++i) {
    aStarNodeData_s* const nodeData = astar::Node(aStarData, ListNode(nodes, i));
    nodeData->connectionMask = static_cast<uint8_t>((nodeData->connectionMask & kept) | (~kept & 0xFF));
    nodeData->flags = static_cast<uint16_t>(static_cast<uint32_t>(nodeData->flags) & 0x7FF);
    nodeData->extraCostScale = kOneCost;
  }
}
DETIP_NATIVE(sub_824F35C0, meMeEnsureStartNodesAreUnrestricted);

// meCalculateCheapestPathCost(outTried, outFailed, outTotal, inst, start, end, startCount, endCount, worstPerNode,
// cheapest, point, scene): a trial path from every start node to the first end node lined up with it along x or z (or
// the last end node when none is). A path that cannot be made (a blocked node, no path found) is counted in
// *outFailed; the others' lengths are summed in *outTotal. *outTried counts the start nodes. Returns the shortest
// length, or cheapest when none is shorter. worstPerNode and point are not read.
float meCalculateCheapestPathCost(uint32_t* outTried, uint32_t* outFailed, float* outTotal, astar::aStarInst_s* inst, const aStarNodeList_s* start, const aStarNodeList_s* end, int32_t startCount, int32_t endCount, float worstPerNode, float cheapest, const mlVec* point, app::appScene_s* scene) {
  *outTried = 0;
  *outTotal = kZeroCost;
  const aStarData_s* aStarData = inst->data;
  *outFailed = 0;
  mlVec startPos;
  mlVec endPos = {};
  for (int32_t i = 0; i < startCount; ++i) {
    const int32_t startNode = ListNode(start, i);
    ++*outTried;
    const aStarNodeData_s* startData = astar::Node(aStarData, startNode);
    bool measured = false;
    if (NodeOpen(startData)) {
      startPos = startData->position;
      int32_t endNode = kNoNode;
      for (int32_t j = 0; j < endCount; ++j) {
        endNode = ListNode(end, j);
        endPos = astar::Node(aStarData, endNode)->position;
        if (endPos.x == startPos.x || endPos.z == startPos.z) {
          break;
        }
      }
      // Retail quirk: with no end nodes the node before the first (-1) is the one tested.
      if (NodeOpen(astar::Node(aStarData, endNode))) {
        astar::aStarInstReset(inst);
        inst->currentNode = startNode;
        inst->destinationNode = endNode;
        inst->status = 1;
        const float secs = app::appSceneGetPauseSecs(scene) > kZeroCost ? kZeroCost : app::appSceneGetTickSecs(scene) * app::appGetTimeScale();
        astar::aStarInstCalculatePath(inst, nullptr, 0xFFFFFFFFu, &startPos, &endPos, secs, kZeroCost);
        if (astar::aStarInstCanGeneratePath(inst)) {
          if (inst->path) {
            gl::glMemFree(inst->path);
            inst->path = nullptr;
          }
          inst->numberOfPathFixups = 0;
          astar::aStarPathGenerate(inst, &inst->path, &startPos, &endPos);
          const float length = astar::aStarPathGetLength(inst->path);
          *outTotal += length;
          cheapest = std::min(cheapest, length);
          measured = true;
        }
      }
    }
    if (!measured) {
      ++*outFailed;
    }
  }
  return cheapest;
}
DETIP_NATIVE(sub_824F3268, meCalculateCheapestPathCost);

// imapDataCellPassability_meGrabBoundaryAStarNodes(listHolder, outMin, outMax, min, max, aStarData): a new node list
// of the nodes along the boundary 8 outside the box (the box grown by 16 into outMin and outMax): the low and high z
// lines walked along x, then the low and high x lines along z, in steps of 16.
void imapDataCellPassability_meGrabBoundaryAStarNodes(aStarNodeList_s** listHolder, mlVec* outMin, mlVec* outMax, const mlVec* min, const mlVec* max, aStarData_s* aStarData) {
  aStarNodeList_s* const list = astar::aStarNodeListAlloc(aStarData);
  *listHolder = list;
  const mlVec margin{kEntryMargin, 0.0f, kEntryMargin};
  *outMin = *min - margin;
  *outMax = *max + margin;
  int32_t nodeA = kNoNode;
  int32_t nodeB = kNoNode;
  // The low and high z lines, walked along x.
  mlVec a{outMin->x + kSideInset, outMin->y, outMin->z + kSideInset};
  mlVec b{outMin->x + kSideInset, outMin->y, outMax->z - kSideInset};
  while (a.x < outMax->x) {
    astar::aStarDataPPGetClosestNodeToPosition(aStarData, &a, &nodeA);
    astar::aStarDataPPGetClosestNodeToPosition(aStarData, &b, &nodeB);
    if (nodeA != kNoNode) {
      AddNode(list, nodeA);
    }
    if (nodeB != kNoNode) {
      AddNode(list, nodeB);
    }
    a.x += kEntryMargin;
    b.x += kEntryMargin;
  }
  // The low and high x lines, walked along z from a cell in.
  const float limit = outMax->z - kSideInset;
  const float startZ = outMin->z + kSideStart;
  a = {outMin->x + kSideInset, outMin->y, startZ};
  b = {outMax->x - kSideInset, outMin->y, startZ};
  while (a.z < limit) {
    astar::aStarDataPPGetClosestNodeToPosition(aStarData, &a, &nodeB);
    astar::aStarDataPPGetClosestNodeToPosition(aStarData, &b, &nodeA);
    if (nodeB != kNoNode) {
      AddNode(list, nodeB);
    }
    if (nodeA != kNoNode) {
      AddNode(list, nodeA);
    }
    a.z += kEntryMargin;
    b.z += kEntryMargin;
  }
}
DETIP_NATIVE(sub_824F2F98, imapDataCellPassability_meGrabBoundaryAStarNodes);

// imapDataCellPassability_meDeterminePassibilitiesFromPermissableNodesBox(out, nodesHolder, min, max, cellData, coords,
// inst, point, side, aStarData, preserve, scene): the passability of the box across a side, into out[side]. The
// boundary nodes around the box are registered with the A* for the trial, and start and end lines are found on either
// side of it (swapped so the end lies in the cell at coords). Paths are tried from every start node: the more fail and
// the longer they run against the box's size, the lower the passability (1 when all run as short as they can, 0 at
// worst). With preserve the start nodes are opened for the trial and put back afterwards. The lists and the given node
// list are freed. Returns 0, out untouched, when the start and end lines are empty or differ in size.
int32_t imapDataCellPassability_meDeterminePassibilitiesFromPermissableNodesBox(float* out, aStarNodeList_s** nodesHolder, const mlVec* min, const mlVec* max, const imapData_s* cellData, const imapCoord_s* coords, astar::aStarInst_s* inst, const mlVec* point, uint32_t side, aStarData_s* aStarData, uint32_t preserve, app::appScene_s* scene) {
  Ptr<ds::dsList_s> preserved = nullptr;
  aStarNodeList_s* boundary = nullptr;
  mlVec boundaryMin;
  mlVec boundaryMax;
  imapDataCellPassability_meGrabBoundaryAStarNodes(&boundary, &boundaryMin, &boundaryMax, min, max, aStarData);
  scene::sceneAStarListRegister(boundary, kTrialLayer);
  aStarNodeList_s* startNodes = nullptr;
  aStarNodeList_s* endNodes = nullptr;
  imapDataCellPassability_meGetStartEndNodes(&startNodes, &endNodes, min, max, side, aStarData);
  const uint32_t startCount = ListCount(startNodes);
  const uint32_t endCount = ListCount(endNodes);
  if (startCount == 0 || endCount == 0 || startCount != endCount) {
    ReleaseTrial(boundary, startNodes, endNodes, nodesHolder);
    return 0;
  }
  // The end line has to be the one in the cell: its first node inside the map's bounds and in the cell at coords.
  const mlVec endPos = astar::Node(aStarData, ListNode(endNodes, 0))->position;
  bool endInCell = !(endPos.x < cellData->minWp.x) && endPos.x < cellData->maxWp.x && !(endPos.z < cellData->minWp.z) && endPos.z < cellData->maxWp.z;
  if (endInCell) {
    imapCoord_s endCell = {};
    imapDataCellGetIMapCoordsFromWp(cellData, &endPos, &endCell);
    endInCell = coords->x == endCell.x && coords->z == endCell.z;
  }
  if (!endInCell) {
    std::swap(startNodes, endNodes);
  }
  ds::dsList_s* preservedList = nullptr;
  if (preserve != 0) {
    mePreserveNodesInList(&preserved, startNodes, aStarData);
    meMeEnsureStartNodesAreUnrestricted(aStarData, startNodes, side);
    preservedList = preserved;
  }
  // The trial: the box's narrow side less a step is the length of the worst path per start node, its area (scaled by
  // 1/256) plus one in steps the best.
  const float width = std::fabs(min->x - max->x);
  const float depth = std::fabs(min->z - max->z);
  const float narrow = std::min(width, depth);
  const float worstPerNode = narrow - kEntryMargin;
  const float bestPerNode = (depth * width * kNarrowScale + kOneCost) * kEntryMargin;
  uint32_t tried = 0;
  uint32_t failed = 0;
  float total = kZeroCost;
  meCalculateCheapestPathCost(&tried, &failed, &total, inst, startNodes, endNodes, static_cast<int32_t>(startCount), static_cast<int32_t>(endCount), worstPerNode, bestPerNode, point, scene);
  if (preserve != 0) {
    meRestoreNodesInList(preservedList, aStarData);
    gl::glMemFree(preservedList);
  }
  const float triedCount = static_cast<float>(tried);
  const float worst = triedCount * worstPerNode;
  const float best = triedCount * bestPerNode;
  float passability = kOneCost;
  if (worst != best) {
    const float failedCount = static_cast<float>(failed);
    const float value = (total + (bestPerNode + kOneCost) * failedCount - best) / (worst - best);
    if (!(value > kOneCost)) {
      passability = std::max(kZeroCost, value);
    }
  }
  out[side] = passability;
  ReleaseTrial(boundary, startNodes, endNodes, nodesHolder);
  return 1;
}
DETIP_NATIVE(sub_824F2C08, imapDataCellPassability_meDeterminePassibilitiesFromPermissableNodesBox);

// imapDataCellPassabilityCalculate(cellData, coords, entry, crossing, inst, scene): the passability of the cell at
// coords from each of its four sides (low x, high x, low z, high z), all 1 to start with: into entry[side] from the A*
// nodes in a slab across the side, into crossing[side] from the nodes in the whole cell (the two x sides share one
// trial, as do the two z sides). The first trial that cannot be made ends the work.
void imapDataCellPassabilityCalculate(const imapData_s* cellData, const imapCoord_s* coords, float* entry, float* crossing, astar::aStarInst_s* inst, app::appScene_s* scene) {
  for (uint32_t side = 0; side < kSides; ++side) {
    crossing[side] = kOneCost;
    entry[side] = kOneCost;
  }
  aStarData_s* const aStarData = inst->data;
  aStarNodeList_s* nodes = nullptr;
  mlVec min;
  mlVec max;
  mlVec centre;
  const float* sharedX = nullptr;
  const float* sharedZ = nullptr;
  for (uint32_t side = 0; side < kSides; ++side) {
    // The cell's centre.
    const float cellSize = cellData->cellFormat->sideLength;
    const float halfCell = cellSize * 0.5f;
    centre.x = cellData->minWp.x + halfCell + static_cast<float>(coords->x) * cellSize;
    centre.y = cellData->minWp.y;
    centre.z = cellData->minWp.z + halfCell + static_cast<float>(coords->z) * cellSize;
    imapDataCellPassability_meGrabPermissableEntryAStarNodes(&nodes, &min, &max, cellData, coords, &centre, side, kEntryMargin, scene);
    if (imapDataCellPassability_meDeterminePassibilitiesFromPermissableNodesBox(entry, &nodes, &min, &max, cellData, coords, inst, &centre, side, aStarData, 1, scene) == 0) {
      return;
    }
    const float*& shared = side < 2 ? sharedX : sharedZ;
    if (shared != nullptr) {
      crossing[side] = *shared;
      continue;
    }
    shared = &crossing[side];
    imapDataCellGetMinMaxWp(cellData, &min, &max, coords);
    nodes = scene::sceneAStarListGrabNodesBox(app::appSceneGetAStar(scene), &min, &max);
    if (imapDataCellPassability_meDeterminePassibilitiesFromPermissableNodesBox(crossing, &nodes, &min, &max, cellData, coords, inst, &centre, side, aStarData, 0, scene) == 0) {
      return;
    }
  }
}
DETIP_NATIVE(sub_824F26D0, imapDataCellPassabilityCalculate);

}  // namespace detip::native::imap

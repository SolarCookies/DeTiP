// support_astar_fill_pp, native: the seed fill over the A* graph's nodes within a box: the fill itself (a breadth first
// walk from the node nearest a position), the visited marks (bit 3 of a node's second flags byte), the open queue of
// nodes still to visit, and a node's successors listed.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_core.h"
#include "game/support/support_core_types.h"
#include "ml/ml_isect.h"

namespace detip::native::support {

namespace {

constexpr uint8_t kNodeVisited = 0x08;  // in the node's second flags byte (+0x0E)
constexpr int32_t kNoParent = -1;

// The successor masks walked: the first four directions (masks 1 to 8) and those past the eighth (the mask's low byte
// is 0 there); the diagonals (16 to 128) are skipped, as the beta's restrictToConnectivity4.
constexpr int32_t kDiagonalMaskFirst = 16;
constexpr int32_t kDiagonalMaskLast = 128;

// The successor list's blocks and the blocks it grows by.
constexpr int32_t kSuccessorBlockSize = 4;
constexpr int32_t kSuccessorAllocSize = 12;

astar::aStarNodeData_s* NodeAt(const astar::aStarData_s* graph, int32_t index) {
  return reinterpret_cast<astar::aStarNodeData_s*>(graph->nodes + static_cast<uint32_t>(static_cast<int32_t>(graph->nodeStride) * index));
}

// Whether the node lies in the fill's box (its x and z, at a height of 0).
bool NodeInBox(const supportAStarFillWorkspace_s* fill, const astar::aStarNodeData_s* node) {
  ml::mlVec v{};
  v = {node->position.x, 0.0f, node->position.z};
  return ml::mlVecInBox(&v, &fill->boxXZMin, &fill->boxXZMax);
}

// Whether a node lies in the fill's box at a height of 0, as the fill inlines it (meCanVisitNode in the beta). A NaN
// coordinate passes each test.
bool NodeInBoxInline(const supportAStarFillWorkspace_s* fill, const astar::aStarNodeData_s* node) {
  if (node->position.x < fill->boxXZMin.x) {
    return false;
  }
  if (fill->boxXZMin.y > 0.0f) {
    return false;
  }
  if (node->position.z < fill->boxXZMin.z) {
    return false;
  }
  if (node->position.x > fill->boxXZMax.x) {
    return false;
  }
  if (fill->boxXZMax.y < 0.0f) {
    return false;
  }
  return !(node->position.z > fill->boxXZMax.z);
}

// The successor list freed as dsList2Free inlines it: its blocks (unless the spare list keeps them), its fields
// cleared, the list itself. (The original also leaves blocks at the guest address -1 alone, which host memory never
// has.)
void FreeList(ds::dsList2_s* list) {
  if (list->base != nullptr && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
  gl::glMemFree(list);
}

// The successors of `node` at `depth` pushed onto the queue when they lie in the box and are not visited yet, and
// marked visited.
void PushSuccessors(supportAStarFillWorkspace_s* fill, const ds::dsList2_s* list, supportAStarFillOpenQueue_s* queue, int32_t node, uint32_t depth) {
  const uint32_t count = list->listSize;
  uint32_t mask = 1;
  for (uint32_t i = 0; i < count; ++i, mask = std::rotl(mask, 1)) {
    const int32_t maskByte = static_cast<int32_t>(mask & 0xFFu);
    if (!(maskByte < kDiagonalMaskFirst) && !(maskByte > kDiagonalMaskLast)) {
      continue;
    }
    const int32_t* entry = reinterpret_cast<const int32_t*>(list->base.get() + static_cast<uint32_t>(static_cast<int32_t>(list->blockSize) * static_cast<int32_t>(i)));
    const int32_t successor = *entry;
    if (!NodeInBoxInline(fill, NodeAt(fill->data, successor)) || meCanVisitNode(fill, successor) != 0) {
      continue;
    }
    meOpenQueuePush(queue, successor, depth + 1, node);
    supportAStarFillPP_meSetIsVisited(fill, *entry, 1);
  }
}

}  // namespace

// supportAStarFillPPSeedFill(fill, position, isIncludedContext, actionContext): a breadth first walk of the A* graph from
// the node nearest the position, through the nodes of the fill's box at a height of 0 and four directions, up to its
// depth limit. Each node popped is passed to the fill's isIncludedFn (all but the first) and then its actionFn, which
// ends the walk by returning 0. Afterwards the nodes still queued are let go (their visited marks cleared for a
// consecutive fill), and a single fill clears every node's visited mark.
void supportAStarFillPPSeedFill(supportAStarFillWorkspace_s* fill, const ml::mlVec* position, void* isIncludedContext, void* actionContext) {
  int32_t startNode = 0;
  supportAStarFillOpenQueue_s queue{};
  const astar::aStarData_s* graph = fill->data;
  const supportAStarFillNodeFunc isIncluded = fill->isIncludedFn;
  const supportAStarFillNodeFunc action = fill->actionFn;
  astar::aStarDataPPGetClosestNodeToPosition(graph, position, &startNode);
  queue.tail = nullptr;
  queue.head = nullptr;
  bool first = true;
  Ptr<ds::dsList2_s> holder = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(holder, kSuccessorBlockSize, kSuccessorAllocSize, 1);
  if (fill->isUsingConsecutiveFills != 0) {
    if (meCanVisitNode(fill, startNode) == 0) {
      meOpenQueuePush(&queue, startNode, 0, kNoParent);
      supportAStarFillPP_meSetIsVisited(fill, startNode, 1);
    }
  } else {
    meOpenQueuePush(&queue, startNode, 0, kNoParent);
    supportAStarFillPP_meSetIsVisited(fill, startNode, 1);
  }
  ds::dsList2_s* list = holder;
  while (queue.head != nullptr) {
    list->listSize = 0;
    list->top = list->base;
    uint32_t depth = 0;
    int32_t parent = 0;
    const int32_t node = meOpenQueuePop(&queue, &depth, &parent);
    if (!(depth < fill->maxDepth)) {
      continue;
    }
    if (!first && isIncluded(node, parent, depth, isIncludedContext) == 0) {
      continue;
    }
    first = false;
    if (action(node, parent, depth, actionContext) == 0) {
      break;
    }
    // The original also passes the free space radius and 1 (checkConnections); the retail successor list reads neither.
    meGetSuccessorList(&holder, graph, node);
    list = holder;
    PushSuccessors(fill, list, &queue, node, depth);
  }
  FreeList(list);
  // The nodes still queued, popped as meOpenQueuePop inlines it (the tail it clears is a register, never stored).
  for (supportAStarFillOpenQueueEntry_s* entry = queue.head; entry != nullptr;) {
    supportAStarFillOpenQueueEntry_s* popped = entry;
    supportAStarFillOpenQueueEntry_s* next = entry->next;
    entry->next = nullptr;
    entry = next;
    const int32_t node = popped->node;
    gl::glMemFree(popped);
    if (fill->isUsingConsecutiveFills != 0) {
      supportAStarFillPP_meSetIsVisited(fill, node, 0);
    }
  }
  if (fill->isUsingConsecutiveFills == 0) {
    const astar::aStarData_s* data = fill->data;
    for (int32_t i = 0; i < data->numberOfNodes; ++i) {
      astar::aStarNodeData_s* each = NodeAt(data, i);
      each->flags2 = static_cast<uint8_t>(each->flags2 & ~kNodeVisited);
    }
  }
}
DETIP_NATIVE(sub_82286D20, supportAStarFillPPSeedFill);

// supportAStarFillPP_meSetIsVisited(fill, index, visited): node `index` marked visited or not, when it is in the box.
void supportAStarFillPP_meSetIsVisited(supportAStarFillWorkspace_s* fill, int32_t index, uint32_t visited) {
  astar::aStarNodeData_s* node = NodeAt(fill->data, index);
  if (!NodeInBox(fill, node)) {
    return;
  }
  node->flags2 = static_cast<uint8_t>((node->flags2 & ~kNodeVisited) | ((visited << 3) & kNodeVisited));
}
DETIP_NATIVE(sub_822870A8, supportAStarFillPP_meSetIsVisited);

// meCanVisitNode(fill, index): for a node in the box, whether it is marked (bit 3, as the original reads it); 1 for a
// node outside the box.
uint32_t meCanVisitNode(const supportAStarFillWorkspace_s* fill, int32_t index) {
  const astar::aStarNodeData_s* node = NodeAt(fill->data, index);
  if (!NodeInBox(fill, node)) {
    return 1;
  }
  return (node->flags2 >> 3) & 1u;
}
DETIP_NATIVE(sub_82287130, meCanVisitNode);

// meOpenQueuePush(queue, node, depth, parent): a new entry for node at the queue's tail.
void meOpenQueuePush(supportAStarFillOpenQueue_s* queue, int32_t node, uint32_t depth, int32_t parent) {
  auto* entry = static_cast<supportAStarFillOpenQueueEntry_s*>(gl::glMemAlloc(sizeof(supportAStarFillOpenQueueEntry_s)));
  entry->node = node;
  entry->parent = parent;
  entry->depth = depth;
  supportAStarFillOpenQueueEntry_s* head = queue->head;
  if (head == nullptr) {
    queue->head = entry;
  }
  supportAStarFillOpenQueueEntry_s* tail = queue->tail;
  if (tail != nullptr) {
    tail->next = entry;
  }
  queue->tail = entry;
  entry->next = nullptr;
}
DETIP_NATIVE(sub_822871C8, meOpenQueuePush);

// meOpenQueuePop(queue, depthOut, parentOut): the head entry taken off the queue and freed; its node, with *depthOut and
// *parentOut set from it. Retail quirk: an empty queue reads the entry at address 0; natively that stops the program.
int32_t meOpenQueuePop(supportAStarFillOpenQueue_s* queue, uint32_t* depthOut, int32_t* parentOut) {
  supportAStarFillOpenQueueEntry_s* head = queue->head;
  if (head == queue->tail) {
    queue->tail = nullptr;
  }
  if (head != nullptr) {
    supportAStarFillOpenQueueEntry_s* next = head->next;
    head->next = nullptr;
    queue->head = next;
  }
  const uint32_t depth = head->depth;
  const int32_t node = head->node;
  *parentOut = head->parent;
  *depthOut = depth;
  gl::glMemFree(head);
  return node;
}
DETIP_NATIVE(sub_82287230, meOpenQueuePop);

// meGetSuccessorList(holder, data, node): every successor of the node in the A* data (through solid and occupied nodes,
// connectivity checked) appended to the list *holder points at (node indices, grown by its block count when full).
void meGetSuccessorList(Ptr<ds::dsList2_s>* holder, const astar::aStarData_s* data, int32_t node) {
  astar::aStarDataGetNodeSuccessorContextIn_s context{};
  context.data = data;
  context.node = node;
  int32_t direction = 0;  // the iterator starts at the first direction
  context.extraCostSolid = 0;
  context.excludeDiagonalsAcrossSolid = 0;
  context.freeSpaceRadius = 0.0f;
  context.surfacesAffectedBy = 0xFFFFFFFFu;
  context.surfaceTable = nullptr;
  context.queryInfo = nullptr;
  context.requiresFreeSpaceTest = 0;
  context.isSurfaceTransitionCostEnabled = 0;
  context.checkConnectivity = 1;
  context.allowSolid = 1;
  context.allowOccupied = 1;
  float cost = 0.0f;
  int32_t successor = 0;
  while (astar::aStarDataPPGetNodeSuccessor(&context, &cost, &successor, &direction) != nullptr) {
    ds::dsList2_s& list = **holder;
    if (list.top == list.max) {
      uint8_t* base = list.base;
      const uint32_t used = static_cast<uint32_t>(list.top.get() - base);
      const uint32_t size = static_cast<uint32_t>(list.allocSize) * static_cast<uint32_t>(list.blockSize) + used;
      uint8_t* grown = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
      list.base = grown;
      list.top = grown + used;
      list.max = grown + size;
    }
    uint8_t* slot = list.top;
    list.listSize = static_cast<uint16_t>(list.listSize + 1);
    list.top = slot + list.blockSize;
    *reinterpret_cast<int32_t*>(slot) = successor;
  }
}
DETIP_NATIVE(sub_822872A8, meGetSuccessorList);

}  // namespace detip::native::support

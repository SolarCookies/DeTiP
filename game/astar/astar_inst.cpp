// astar_inst, native: path searches: one search state per user over a shared graph, and the path it produces.

#include <algorithm>
#include <cstdint>
#include <format>
#include <vector>

#include "game/astar/astar.h"
#include "game/astar/astar_nodestates.h"
#include "game/astar/astar_pending.h"
#include "game/astar/astar_support.h"
#include "game/debug/debug_algorithms.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"
#include "core/frame_stats.h"
#include "core/native.h"
#include "core/profile.h"

namespace detip::native::astar {

namespace {

namespace fpu = ml::fpu;
using ds::dsLinkedListNode_s;

constexpr uint32_t kStatusStarting = 1;   // aStarInst_s.status: a search set up, not started
constexpr uint32_t kStatusSearching = 2;  // aStarInst_s.status: a search under way
constexpr uint32_t kStatusFound = 3;      // aStarInst_s.status once a path is found
constexpr float kFreeSpaceTestRadius = 8.0f;  // 0x82152408: radii above this need the free space test
constexpr int32_t kHistoryLength = 20;        // aStarInst_s.previousCalls

// The path is freed and forgotten.
void FreePath(aStarInst_s* inst) {
  if (inst->path) {
    gl::glMemFree(inst->path);
    inst->path = nullptr;
  }
}

dsLinkedListNode_s* Sentinel(aStarInst_s* inst) {
  return &inst->openListSentinel;
}

dsLinkedListNode_s* Link(aStarNodeInst_s* nodeInst) {
  return &nodeInst->openNode;
}

aStarNodeInst_s* NodeInstOf(dsLinkedListNode_s* link) {
  return reinterpret_cast<aStarNodeInst_s*>(link);
}

// Native only: a node state the search wrote, noted in its array's record (astar_nodestates.h) so the next reset clears
// it. No record in the original forms (debug_algorithms.h).
void NoteWritten(aStarNodeStateLog* log, const void* state) {
  if (log != nullptr) {
    log->Written(static_cast<const aStarNodeInst_s*>(state));
  }
}

// The record of the search's state array, null in the original forms. Taken with the path finder's lock held.
aStarNodeStateLog* WriteLogOf(const aStarInst_s* inst) {
  if (debug::debugAlgorithmsOriginal() || inst->nodeInstances == nullptr) {
    return nullptr;
  }
  return aStarNodeStatesLog(inst->nodeInstances, inst->numberOfNodes);
}

// dsLinkedList insert, inlined: the node state goes after the end of the chain the sentinel's previous link starts
// (the sentinel itself while that link is null). Nothing ever sets the sentinel's previous link, so every state goes in
// at the front of the open list.
void OpenListInsert(aStarInst_s* inst, aStarNodeInst_s* nodeInst, aStarNodeStateLog* log) {
  dsLinkedListNode_s* last = Sentinel(inst);
  while (last->prevPtr) {
    last = last->prevPtr;
  }
  dsLinkedListNode_s* link = Link(nodeInst);
  dsLinkedListNode_s* following = last->nextPtr;
  last->nextPtr = link;
  link->prevPtr = last;
  link->nextPtr = following;
  NoteWritten(log, link);
  if (following != nullptr) {
    following->prevPtr = link;
    NoteWritten(log, following);
  }
}

// The open list's scan as the original makes it: the first state in list order of the lowest total cost.
dsLinkedListNode_s* ScanForCheapest(aStarInst_s* inst) {
  dsLinkedListNode_s* best = Sentinel(inst)->nextPtr;
  if (best == nullptr) {
    return nullptr;
  }
  for (dsLinkedListNode_s* other = best->nextPtr; other != nullptr; other = other->nextPtr) {
    if (NodeInstOf(other)->totalCost < NodeInstOf(best)->totalCost) {
      best = other;
    }
  }
  return best;
}

// Native only: the open list's order kept in a binary heap beside it, so the cheapest state is found in logarithmic
// time instead of by a scan of the whole list (docs/native_threading.md 9.2 and 16.2). The list stays as it is; the
// heap only answers which of its states the scan would pick. The scan keeps the first state of strictly lowest total
// cost in list order, and every state goes in at the list's front and leaves it only when expanded, so list order is
// newest first: the heap orders by total cost, then by the order the states joined, newest first. A state whose cost
// drops while it is open keeps its place in the list, so it keeps its order and only moves in the heap.
//
// One heap a thread, made from the list once a call of the search finds it longer than kHeapFromLength (shorter lists
// are scanned as the original scans them), so a search that a node budget spreads over several calls (never natively:
// maxNodesPerSec is always 0) carries nothing over but the list itself.
class OpenHeap {
 public:
  // The heap made from the search's open list as it stands. False when the list holds a link outside the search's
  // states (then the call scans instead).
  bool Build(aStarInst_s* inst) {
    inst_ = inst;
    heap_.clear();
    const size_t states = static_cast<size_t>(std::max(0, inst->numberOfNodes));
    if (position_.size() < states) {
      position_.resize(states, kNotInHeap);
    }
    for (dsLinkedListNode_s* link = Sentinel(inst)->nextPtr; link != nullptr; link = link->nextPtr) {
      const int32_t node = IndexOf(link);
      if (node < 0) {
        Release();
        return false;
      }
      heap_.push_back({node, 0});
    }
    // The list's front is its newest state.
    const uint32_t count = static_cast<uint32_t>(heap_.size());
    for (uint32_t i = 0; i < count; ++i) {
      heap_[i].order = count - 1 - i;
      position_[static_cast<size_t>(heap_[i].node)] = static_cast<int32_t>(i);
    }
    nextOrder_ = count;
    for (size_t i = heap_.size() / 2; i-- > 0;) {
      SiftDown(i);
    }
    return true;
  }

  bool Empty() const { return heap_.empty(); }

  // The state the scan would pick.
  aStarNodeInst_s* Top() const { return NodeInst(inst_, heap_.front().node); }

  void Pop() {
    position_[static_cast<size_t>(heap_.front().node)] = kNotInHeap;
    heap_.front() = heap_.back();
    heap_.pop_back();
    if (!heap_.empty()) {
      position_[static_cast<size_t>(heap_.front().node)] = 0;
      SiftDown(0);
    }
  }

  // A state just put at the list's front. False for one outside the search's states, which the heap cannot follow.
  bool Push(const aStarNodeInst_s* state) {
    const int32_t node = IndexOf(state);
    if (node < 0) {
      return false;
    }
    heap_.push_back({node, nextOrder_++});
    position_[static_cast<size_t>(node)] = static_cast<int32_t>(heap_.size() - 1);
    SiftUp(heap_.size() - 1);
    return true;
  }

  // A state whose total cost changed, if it is one of the heap's (an open state of another search's list is not).
  void Update(const aStarNodeInst_s* state) {
    const int32_t node = IndexOf(state);
    if (node < 0 || position_[static_cast<size_t>(node)] == kNotInHeap) {
      return;
    }
    const size_t at = static_cast<size_t>(position_[static_cast<size_t>(node)]);
    SiftUp(at);
    SiftDown(static_cast<size_t>(position_[static_cast<size_t>(node)]));
  }

  // Every position forgotten, ready for the next search.
  void Release() {
    for (const Entry& entry : heap_) {
      position_[static_cast<size_t>(entry.node)] = kNotInHeap;
    }
    heap_.clear();
  }

 private:
  static constexpr int32_t kNotInHeap = -1;

  struct Entry {
    int32_t node;
    uint32_t order;  // when it joined the list; later is nearer the list's front
  };

  // The state's index, -1 for a link outside the search's states.
  int32_t IndexOf(const void* link) const {
    const uintptr_t offset = reinterpret_cast<uintptr_t>(link) - reinterpret_cast<uintptr_t>(inst_->nodeInstances.get());
    const size_t index = offset / sizeof(aStarNodeInst_s);
    if (offset % sizeof(aStarNodeInst_s) != 0 || index >= position_.size() || static_cast<int64_t>(index) >= inst_->numberOfNodes) {
      return -1;
    }
    return static_cast<int32_t>(index);
  }

  // Whether the scan would reach a before b: a lower total cost, or the same and nearer the list's front.
  bool Before(const Entry& a, const Entry& b) const {
    const float costA = NodeInst(inst_, a.node)->totalCost;
    const float costB = NodeInst(inst_, b.node)->totalCost;
    if (costA < costB) {
      return true;
    }
    if (costB < costA) {
      return false;
    }
    return a.order > b.order;
  }

  void Place(size_t at, const Entry& entry) {
    heap_[at] = entry;
    position_[static_cast<size_t>(entry.node)] = static_cast<int32_t>(at);
  }

  void SiftUp(size_t at) {
    const Entry entry = heap_[at];
    while (at > 0) {
      const size_t parent = (at - 1) / 2;
      if (!Before(entry, heap_[parent])) {
        break;
      }
      Place(at, heap_[parent]);
      at = parent;
    }
    Place(at, entry);
  }

  void SiftDown(size_t at) {
    const Entry entry = heap_[at];
    const size_t count = heap_.size();
    for (;;) {
      size_t child = at * 2 + 1;
      if (child >= count) {
        break;
      }
      if (child + 1 < count && Before(heap_[child + 1], heap_[child])) {
        ++child;
      }
      if (!Before(heap_[child], entry)) {
        break;
      }
      Place(at, heap_[child]);
      at = child;
    }
    Place(at, entry);
  }

  const aStarInst_s* inst_ = nullptr;
  std::vector<Entry> heap_;
  std::vector<int32_t> position_;  // per state: its place in heap_, or kNotInHeap
  uint32_t nextOrder_ = 0;
};

OpenHeap& ThreadOpenHeap() {
  thread_local OpenHeap heap;
  return heap;
}

// The heap given back for the next search however the search's call ends.
struct OpenHeapRelease {
  OpenHeap*& heap;
  ~OpenHeapRelease() {
    if (heap != nullptr) {
      heap->Release();
    }
  }
};

// The open list's length from which the heap is used. Most searches in a garden expand a few nodes, where scanning a
// short list costs less than keeping a heap; the heap takes over once the list grows past this.
constexpr uint32_t kHeapFromLength = 24;

uint32_t OpenListLength(aStarInst_s* inst) {
  uint32_t length = 0;
  for (const dsLinkedListNode_s* link = Sentinel(inst)->nextPtr; link != nullptr; link = link->nextPtr) {
    ++length;
  }
  return length;
}

// aStarDataPPGetClosestNodeToPositionForceLayer for layer 1, inlined: a solid node of the overlay layer is replaced by
// the base layer node under the position.
void ForceBaseLayerIfSolid(const aStarDataPP_s* pp, int32_t* node, const mlVec* position) {
  const int32_t index = *node;
  if (SolidCount(Node(&pp->data, index)) == 0 || index < pp->numberOfNodesBase) {
    return;
  }
  const int32_t number_of_nodes_x = pp->numberOfNodesBaseX;
  int32_t x;
  int32_t z;
  meGetClosestNodeToPositionOnLayer(position, pp->nodeSize, pp->minBaseX, pp->minBaseZ, number_of_nodes_x, pp->numberOfNodesBaseZ, &x, &z);
  *node = static_cast<int32_t>(static_cast<uint32_t>(number_of_nodes_x) * static_cast<uint32_t>(z) + static_cast<uint32_t>(x));
}

// The start node of a search, found again through the graph pointer each time as the original does.
aStarNodeData_s* StartNode(const aStarInst_s* inst, int32_t node) {
  return Node(inst->data.get(), node);
}

// Native only: the nodes one call of the search expands, counted into --frame-stats and plotted for the profiler as the
// call returns (core/frame_stats.h, core/profile.h). Nothing of the game reads it.
struct ExpandedNodes {
  uint32_t nodes = 0;
  ~ExpandedNodes() {
    profile::FrameStatsCount(profile::FrameCount::kAStarNodes, nodes);
    DETIP_PLOT("A* nodes expanded per search", nodes);
  }
};

}  // namespace

// aStarInstInitialiseForData(inst, nodeInstances, data, numberOfNodes): a cleared search over data with its node states
// (the old ones when nodeInstances is null) numbered, every surface costing 1 and no transition mask.
void aStarInstInitialiseForData(aStarInst_s* inst, aStarNodeInst_s* nodeInstances, aStarData_s* data, int32_t numberOfNodes) {
  FreePath(inst);
  if (nodeInstances == nullptr) {
    nodeInstances = inst->nodeInstances;
  }
  gl::glMemClear1(inst, 0, sizeof(aStarInst_s));
  inst->numberOfNodes = numberOfNodes;
  inst->data = data;
  inst->destinationNode = -1;
  inst->currentNode = -1;
  inst->nodeInstances = nodeInstances;
  for (int32_t i = 0; i < numberOfNodes; ++i) {
    NodeInst(inst, i)->node = static_cast<int16_t>(i);
  }
  if (!debug::debugAlgorithmsOriginal() && nodeInstances != nullptr) {
    const aStarNodeStatesLock lock;
    aStarNodeStatesLog(nodeInstances, numberOfNodes)->AllWritten();
  }
  for (float& cost : inst->surfaces.costs) {
    cost = 1.0f;
  }
  inst->surfaces.transitionMask = nullptr;
  inst->surfaces.transitionCost = 0.0f;
  inst->status = 0;
}
DETIP_NATIVE(sub_821D75F0, aStarInstInitialiseForData);

// aStarInstFree(inst): the search, its path and its transition mask freed.
void aStarInstFree(aStarInst_s* inst) {
  FreePath(inst);
  if (inst->surfaces.transitionMask) {
    gl::glMemFree(inst->surfaces.transitionMask);
    inst->surfaces.transitionMask = nullptr;
  }
  gl::glMemFree(inst);
}
DETIP_NATIVE(sub_821D76C8, aStarInstFree);

// aStarInstReset(inst): every node state cleared, the open list emptied, no current or destination node, no path and
// status 0. (IDA names it aStarInstInitialiseTarget; the beta's aStarInstReset is this one.)
//
// Natively only the states written since the last clear are cleared, which leaves the array as the whole clear does
// (astar_nodestates.h); the check mode then tests every state (debug_algorithms.h).
void aStarInstReset(aStarInst_s* inst) {
  DETIP_ZONE("aStarInstReset");
  if (debug::debugAlgorithmsOriginal() || inst->nodeInstances == nullptr) {
    gl::glMemClear1(inst->nodeInstances, 0, static_cast<uint32_t>(inst->numberOfNodes) * sizeof(aStarNodeInst_s));
  } else {
    const aStarNodeStatesLock lock;
    aStarNodeStatesLog(inst->nodeInstances, inst->numberOfNodes)->Clear(inst->numberOfNodes);
    if (debug::debugAlgorithmsCheck()) {
      const auto* const bytes = reinterpret_cast<const uint8_t*>(inst->nodeInstances.get());
      const size_t size = static_cast<size_t>(std::max(0, inst->numberOfNodes)) * sizeof(aStarNodeInst_s);
      size_t dirty = 0;
      while (dirty < size && bytes[dirty] == 0) {
        ++dirty;
      }
      debug::debugAlgorithmChecked(debug::AlgorithmCheck::kAStarClear, dirty == size, [&] { return std::format("node state {} not cleared ({} states)", dirty / sizeof(aStarNodeInst_s), inst->numberOfNodes); });
    }
  }
  inst->openListSentinel.prevPtr = nullptr;
  inst->openListSentinel.nextPtr = nullptr;
  inst->destinationNode = -1;
  inst->currentNode = -1;
  FreePath(inst);
  inst->numberOfPathFixups = 0;
  inst->status = 0;
}
DETIP_NATIVE(sub_821D7728, aStarInstReset);

// aStarInstCanGeneratePath(inst): true once the search has found a valid path.
bool aStarInstCanGeneratePath(const aStarInst_s* inst) {
  return inst->status == kStatusFound && inst->valid != 0;
}
DETIP_NATIVE(sub_821D77D8, aStarInstCanGeneratePath);

// aStarInstGeneratePath(inst, initialPosition, finalPosition): the path rebuilt from the search's result between the
// two positions (aStarPathGenerate), with the fix up count reset. Returns the path, null when there is none. (IDA names
// it aStarInstIsPathStillClear; the beta's aStarInstGeneratePath matches it.)
ds::dsList_s* aStarInstGeneratePath(aStarInst_s* inst, const mlVec* initialPosition, const mlVec* finalPosition) {
  FreePath(inst);
  inst->numberOfPathFixups = 0;
  aStarPathGenerate(inst, &inst->path, initialPosition, finalPosition);
  return inst->path;
}
DETIP_NATIVE(sub_821D7D48, aStarInstGeneratePath);

// aStarInstCalculatePath(inst, queryInfo, surfacesAffectedBy, startPosition, destinationPosition, secs,
// freeSpaceRadius): runs the search for secs. Solid overlay start and destination nodes move to the base layer first.
// While it runs, the start node's occupancy, solid count, surface and free space radius are cleared (and put back
// after: the surface field gets the surface the node counted as, its override when it had one), and a start node
// walled in by solid or occupied neighbours lets the search cross them. A new search (status 1) seeds the open list
// with the destination, so the search runs from the destination back to the start. The call's ticks go into the
// history unless it is off or a valid path was found. Returns the status.
int32_t aStarInstCalculatePath(aStarInst_s* inst, const void* queryInfo, uint32_t surfacesAffectedBy, const mlVec* startPosition, const mlVec* destinationPosition, float secs, float freeSpaceRadius) {
  DETIP_ZONE("aStarInstCalculatePath");
  profile::FrameStatsCount(profile::FrameCount::kAStarSearches, 1);
  const aStarNodeStatesLock lock;  // native only (astar_nodestates.h)
  const aStarDataPP_s* pp = reinterpret_cast<const aStarDataPP_s*>(inst->data.get());
  ForceBaseLayerIfSolid(pp, &inst->currentNode, startPosition);
  ForceBaseLayerIfSolid(pp, &inst->destinationNode, destinationPosition);

  const int32_t current = inst->currentNode;
  const aStarSurfaceTable_s* surfaces = &inst->surfaces;
  uint32_t allow_solid = 0;
  uint32_t allow_occupied = 0;
  if (aStarDataIsSolid(&pp->data, current, surfaces)) {
    if (aStarDataIsNodeIsolatedSolidOnly(&pp->data, current, surfaces, freeSpaceRadius)) {
      allow_solid = 1;
    } else if (aStarDataIsNodeIsolated(inst->data, current, surfaces, freeSpaceRadius, 0, 1)) {
      allow_occupied = 1;
    }
  }
  if (OccupancyCount(StartNode(inst, current)) != 0) {
    if (aStarDataIsNodeIsolated(inst->data, current, surfaces, freeSpaceRadius, 0, 1) && !aStarDataIsNodeIsolatedSolidOnly(inst->data, current, surfaces, freeSpaceRadius)) {
      allow_occupied = 1;
    }
  }

  // The start node's state, kept to be put back after the search.
  const aStarNodeData_s* start = StartNode(inst, current);
  const uint16_t start_flags = start->flags;
  const uint32_t occupancy_count = GetBits(start_flags, kNodeOccupancyCountShift, 5);
  const uint32_t solid_count = GetBits(start_flags, kNodeSolidCountShift, 4);
  const uint8_t surface = SurfaceOf(start);
  const float start_free_space_radius = start->freeSpaceRadius;
  SetBits(StartNode(inst, current)->flags, kNodeOccupancyCountShift, 5, 0);
  SetBits(StartNode(inst, current)->flags, kNodeSolidCountShift, 4, 0);
  StartNode(inst, current)->surface = 0;
  StartNode(inst, current)->freeSpaceRadius = 0.0f;

  const uint32_t status = inst->status;
  bool search = status == kStatusSearching;
  if (status == kStatusStarting) {
    inst->clock = 0.0f;
    inst->valid = 0;
    inst->status = kStatusSearching;
    search = true;
    if (aStarDataIsNodeIsolated(inst->data, inst->destinationNode, surfaces, 0.0f, 1, 0) && !aStarInst_meAreNodesConnected(inst, inst->currentNode, inst->destinationNode)) {
      inst->status = kStatusFound;  // an isolated destination the start is not next to: nothing to search
      search = false;
    } else {
      const int32_t destination = inst->destinationNode;
      aStarNodeInst_s* seed = NodeInst(inst, destination);
      seed->node = static_cast<int16_t>(destination);
      seed->totalCost = 0.0f;
      seed->costFromStart = 0.0f;
      const aStarData_s* data = inst->data;
      const mlVec& from = Node(data, inst->currentNode)->position;
      const mlVec& to = Node(data, inst->destinationNode)->position;
      seed->parent = 0;
      const float distance = Distance(from, to);
      // fctidz, then the low halfword of the result back to float.
      const uint16_t estimate = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(data->heuristicScalar * distance)));
      seed->costToGoal = static_cast<float>(estimate);
      aStarNodeStateLog* const log = WriteLogOf(inst);
      NoteWritten(log, seed);
      OpenListInsert(inst, seed, log);
    }
  }
  if (search && aStarInst_meInstContinueProcessing(inst, queryInfo, surfacesAffectedBy, secs, freeSpaceRadius, allow_solid, 1, allow_occupied) != 0) {
    inst->status = kStatusFound;
  }

  SetBits(StartNode(inst, current)->flags, kNodeOccupancyCountShift, 5, occupancy_count);
  SetBits(StartNode(inst, current)->flags, kNodeSolidCountShift, 4, solid_count);
  StartNode(inst, current)->surface = surface;
  StartNode(inst, current)->freeSpaceRadius = start_free_space_radius;

  if (inst->disableHistory != 0 || (inst->status == kStatusFound && inst->valid != 0)) {
    return static_cast<int32_t>(inst->status);
  }
  inst->previousCalls[inst->currentCallIndex] = GameTicks();
  const int32_t next = inst->currentCallIndex + 1;
  const int32_t result = static_cast<int32_t>(inst->status);
  inst->currentCallIndex = next;
  if (next >= kHistoryLength) {
    inst->currentCallIndex = 0;
  }
  return result;
}
DETIP_NATIVE(sub_821D7800, aStarInstCalculatePath);

// aStarInst_meInstContinueProcessing(inst, queryInfo, surfacesAffectedBy, secs, freeSpaceRadius, allowSolid, unused,
// allowOccupied): the search itself, from the open list toward the start node (currentNode). With a node budget
// (maxNodesPerSec) the clock decides how many nodes this call expands, and none until a whole node's time has passed.
// The cheapest open node is expanded each step: each successor reached more cheaply than before gets its cost from the
// start, the heuristic estimate to the start node and its parent (stored plus one), and joins the open list if it was
// not on it. Returns 1 when the search is over (the start reached, which marks the result valid, or nothing left open)
// and 0 while it goes on.
int32_t aStarInst_meInstContinueProcessing(aStarInst_s* inst, const void* queryInfo, uint32_t surfacesAffectedBy, float secs, float freeSpaceRadius, uint32_t allowSolid, uint32_t unused, uint32_t allowOccupied) {
  const float max_nodes_per_sec = inst->maxNodesPerSec;
  const dsLinkedListNode_s* goal = Link(NodeInst(inst, inst->currentNode));
  int32_t budget = 0;
  if (max_nodes_per_sec != 0.0f) {
    inst->clock += secs;
    const float period = 1.0f / max_nodes_per_sec;
    if (inst->clock < period) {
      return 0;
    }
    float remaining;
    do {
      ++budget;
      remaining = inst->clock - period;
      inst->clock = remaining;
    } while (!(remaining < period));
  }

  const aStarSurfaceTable_s* surfaces = &inst->surfaces;
  aStarDataGetNodeSuccessorContextIn_s context;
  context.data = inst->data.get();
  context.node = 0;
  context.checkConnectivity = 1;
  context.allowSolid = allowSolid;
  context.extraCostSolid = 0;
  context.excludeDiagonalsAcrossSolid = 0;
  context.allowOccupied = allowOccupied;
  context.surfacesAffectedBy = surfacesAffectedBy;
  context.surfaceTable = surfaces;
  context.queryInfo = queryInfo;
  context.requiresFreeSpaceTest = freeSpaceRadius > kFreeSpaceTestRadius ? 1u : 0u;
  context.freeSpaceRadius = freeSpaceRadius;
  context.isSurfaceTransitionCostEnabled = surfaces != nullptr && surfaces->transitionMask ? 1u : 0u;

  int32_t expanded = 0;
  ExpandedNodes counted;  // native only: for the profiler and --frame-stats

  // Native only: the heap that finds the cheapest open state once the list is long, and the record of the states
  // written (both off in the original forms, debug_algorithms.h).
  const aStarNodeStatesLock lock;
  aStarNodeStateLog* const log = WriteLogOf(inst);
  const bool check = debug::debugAlgorithmsCheck();
  bool heapAllowed = !debug::debugAlgorithmsOriginal();
  uint32_t scannedLength = heapAllowed ? OpenListLength(inst) : 0;  // the list's length while it is scanned
  OpenHeap* heap = nullptr;
  const OpenHeapRelease release{heap};

  for (;;) {
    if (heap == nullptr && heapAllowed && scannedLength > kHeapFromLength) {
      heapAllowed = ThreadOpenHeap().Build(inst);
      if (heapAllowed) {
        heap = &ThreadOpenHeap();
      }
    }
    dsLinkedListNode_s* best = nullptr;
    if (heap == nullptr) {
      best = ScanForCheapest(inst);
      if (best != nullptr && scannedLength > 0) {
        --scannedLength;
      }
    } else {
      best = heap->Empty() ? nullptr : Link(heap->Top());
      if (check) {
        const dsLinkedListNode_s* const scanned = ScanForCheapest(inst);
        debug::debugAlgorithmChecked(debug::AlgorithmCheck::kAStarPick, best == scanned, [&] { return std::format("heap picked node {} (total cost {}), the scan node {} (total cost {})", best != nullptr ? NodeInstOf(best)->node : -1, best != nullptr ? NodeInstOf(best)->totalCost : 0.0f, scanned != nullptr ? NodeInstOf(const_cast<dsLinkedListNode_s*>(scanned))->node : -1, scanned != nullptr ? NodeInstOf(const_cast<dsLinkedListNode_s*>(scanned))->totalCost : 0.0f); });
      }
      if (best != nullptr) {
        heap->Pop();
      }
    }
    if (best == nullptr) {
      return 1;
    }

    // dsLinkedList remove, inlined.
    if (dsLinkedListNode_s* previous = best->prevPtr; previous != nullptr) {
      previous->nextPtr = best->nextPtr;
      NoteWritten(log, previous);
    }
    if (dsLinkedListNode_s* following = best->nextPtr; following != nullptr) {
      following->prevPtr = best->prevPtr;
      NoteWritten(log, following);
    }
    best->prevPtr = nullptr;
    best->nextPtr = nullptr;
    NoteWritten(log, best);
    if (best == goal) {
      inst->valid = 1;
      return 1;
    }

    aStarNodeInst_s* expanding = NodeInstOf(best);
    ++counted.nodes;
    context.node = expanding->node;
    int32_t direction = 0;
    float step_cost;
    int32_t successor;
    const float cost_from_start = expanding->costFromStart;
    while (aStarDataPPGetNodeSuccessor(&context, &step_cost, &successor, &direction) != nullptr) {
      const float cost = step_cost + cost_from_start;
      aStarNodeInst_s* reached = NodeInst(inst, successor);
      const bool was_open = static_cast<bool>(reached->openNode.prevPtr);
      reached->node = static_cast<int16_t>(successor);
      NoteWritten(log, reached);
      if ((was_open || reached->closed != 0) && reached->costFromStart <= cost) {
        continue;
      }
      const aStarData_s* data = inst->data;
      const float heuristic_scalar = data->heuristicScalar;
      const mlVec& from = Node(data, static_cast<int16_t>(successor))->position;
      const mlVec& to = Node(data, inst->currentNode)->position;
      reached->costFromStart = cost;
      const float cost_to_goal = heuristic_scalar * Distance(from, to);
      reached->costToGoal = cost_to_goal;
      reached->totalCost = cost_to_goal + cost;
      const uint16_t parent = static_cast<uint16_t>(static_cast<uint16_t>(expanding->node) + 1u);
      reached->closed = 0;
      reached->parent = static_cast<int16_t>(parent);
      if (!was_open) {
        OpenListInsert(inst, reached, log);
        if (heap == nullptr) {
          ++scannedLength;
        } else if (!heap->Push(reached)) {
          heap->Release();
          heap = nullptr;  // the rest of this call scans, as the original does
          heapAllowed = false;
        }
      } else if (heap != nullptr) {
        heap->Update(reached);
      }
    }
    expanding->closed = 1;
    if (budget != 0 && ++expanded >= budget) {
      return 0;
    }
  }
}
DETIP_NATIVE(sub_821D7DA8, aStarInst_meInstContinueProcessing);

// aStarInst_meAreNodesConnected(inst, from, to): true when `to` is among the successors of `from`, allowing solid and
// occupied nodes.
bool aStarInst_meAreNodesConnected(const aStarInst_s* inst, int32_t from, int32_t to) {
  aStarDataGetNodeSuccessorContextIn_s context;
  context.data = inst->data.get();
  context.node = from;
  context.checkConnectivity = 1;
  context.allowSolid = 1;
  context.extraCostSolid = 0;
  context.excludeDiagonalsAcrossSolid = 0;
  context.allowOccupied = 1;
  context.surfacesAffectedBy = 0xFFFFFFFFu;
  context.surfaceTable = nullptr;
  context.queryInfo = nullptr;
  context.requiresFreeSpaceTest = 0;
  context.freeSpaceRadius = 0.0f;
  context.isSurfaceTransitionCostEnabled = 0;
  int32_t direction = 0;
  float cost;
  int32_t successor;
  while (aStarDataPPGetNodeSuccessor(&context, &cost, &successor, &direction) != nullptr) {
    if (to == successor) {
      return true;
    }
  }
  return false;
}
DETIP_NATIVE(sub_821D80C0, aStarInst_meAreNodesConnected);

// aStarInst_Serialise(stream, inst): the counts, the node states and graph as pointers, the path, the search state, the
// surface table and the history switch. The status goes through without touching the stream's success. Returns 1.
int32_t aStarInst_Serialise(serialise::serialiseStream_s* stream, aStarInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarInst_s));
  RWInt(stream, &inst->numberOfNodes, "numberOfNodes");
  RWPointer(stream, &inst->nodeInstances, "nodeInstances");
  RWPointer(stream, &inst->data, "data");
  aStarPathSerialise(stream, &inst->path);
  RWInt(stream, &inst->destinationNode, "destinationNode");
  RWInt(stream, &inst->currentNode, "currentNode");
  RWFloat(stream, &inst->maxNodesPerSec, "maxNodesPerSec");
  RWFloat(stream, &inst->clock, "clock");
  RWIntLeaveSuccess(stream, &inst->status, "status");
  RWBool(stream, &inst->valid, "valid");
  RWInt(stream, &inst->numberOfPathFixups, "numberOfPathFixups");
  RWStructure(stream, &inst->surfaces, "surfaces", kTypeIdSurfaceTable, 1, aStarSurfaceTable_Serialise);
  RWBool(stream, &inst->disableHistory, "disableHistory");
  return 1;
}
DETIP_NATIVE(sub_821D8198, aStarInst_Serialise);

}  // namespace detip::native::astar

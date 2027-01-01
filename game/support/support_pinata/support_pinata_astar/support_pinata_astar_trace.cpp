// support_pinata_astar_trace, native: tracing along the A* graph to find where a way is blocked: the side steps a trace
// takes and the node a step from a position lands on.

#include <cstdint>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_support.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

using namespace world;

namespace {

constexpr float kStepLength = 16.0f;  // 0x8200843C
constexpr float kQuarterTurn = 1.57079637050628662109375f;          // 0x82161234 (0x3FC90FDB), pi / 2
constexpr float kThreeEighthsTurn = 2.35619449615478515625f;        // 0x821613E8 (0x4016CBE4), 3 pi / 4
constexpr float kMinusQuarterTurn = -1.57079637050628662109375f;    // 0x82161230 (0xBFC90FDB)
constexpr float kHalfTurn = 3.1415927410125732421875f;              // 0x8216123C (0x40490FDB), pi
constexpr float kLeft = 1.0f;    // 0x8215C734: the turn of the left trace
constexpr float kRight = -1.0f;  // 0x820F5ABC: the turn of the right trace
constexpr float kMaxTraceDistanceSquared = 256.0f;  // 0x821611CC: 16 squared

// One head of a trace: its node, the blocked node beside it and its direction.
struct TraceHead {
  int32_t node;
  int32_t blocked;
  ml::mlVec dir;
};

// The node list a trace fills, emptied (its count cleared, its end back at its start), or made on first use.
void ResetNodeList(astar::aStarData_s* data, astar::aStarNodeList_s** holder) {
  astar::aStarNodeList_s* list = *holder;
  if (list != nullptr) {
    list->nodeList.listSize = 0;
    list->nodeList.top = list->nodeList.base;
    return;
  }
  *holder = astar::aStarNodeListAlloc(data);
}

// A node appended to a node list.
void AppendNode(astar::aStarNodeList_s* list, int32_t node) {
  SetListUnit(ds::dsList2Insert(&list->nodeList), node);
}

// Whether a node list already holds the node.
bool ListHolds(const astar::aStarNodeList_s* list, int32_t node) {
  const int32_t count = list->nodeList.listSize;
  for (int32_t i = 0; i < count; ++i) {
    if (node == ListNode(list, i)) {
      return true;
    }
  }
  return false;
}

// One trace head stepped by meStep; nonzero while it goes on. The original passes the step length in f2 and
// supportPinataAStarIsNodeBlocked in a stack slot, neither read.
uint32_t Step(TraceHead* head, const astar::aStarData_s* data, const astar::aStarSurfaceTable_s* surfaces, int32_t node, float turn, float size) {
  return meStep(&head->node, &head->blocked, &head->dir, data, surfaces, node, turn, kStepLength, size);
}

}  // namespace

// meStepForwards(side, node, base, from, dir, data, surfaces, turn, unused, size): the step to the side of dir (a
// quarter turn, then three eighths, scaled by turn) that lands on a blocked node: *node gets that node (-1 when
// neither is) and *side the quarter turned direction when only the second step is blocked. Nonzero when one was.
uint32_t meStepForwards(ml::mlVec* side, int32_t* node, const ml::mlVec* base, int32_t from, const ml::mlVec* dir, const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaces, float turn, [[maybe_unused]] float unused, float size) {
  *node = -1;
  ml::mlVec quarter;
  ml::mlVec firstPos;
  int32_t found = 0;
  ml::mlVecRotateYaw(&quarter, dir, turn * kQuarterTurn);
  meGetNodeInDirection(&found, &firstPos, base, &quarter, aStarData);
  const int32_t first = found;
  if (supportPinataAStarIsNodeBlocked(aStarData, first, from, surfaces, size) != 0) {
    *node = first;
    return 1;
  }
  ml::mlVec threeEighths;
  ml::mlVec secondPos;
  ml::mlVecRotateYaw(&threeEighths, dir, turn * kThreeEighthsTurn);
  meGetNodeInDirection(&found, &secondPos, base, &threeEighths, aStarData);
  const int32_t second = found;
  if (supportPinataAStarIsNodeBlocked(aStarData, second, from, surfaces, size) == 0) {
    return 0;
  }
  *side = quarter;
  *node = second;
  return 1;
}
DETIP_NATIVE(sub_8255EDD0, meStepForwards);

// meGetNodeInDirection(node, pos, base, dir, data): pos set 16 along dir from base (y then flattened to 0), and the A*
// node closest to it written to *node; returns what aStarDataPPGetClosestNodeToPosition does.
uint32_t meGetNodeInDirection(int32_t* node, ml::mlVec* pos, const ml::mlVec* base, const ml::mlVec* dir, const astar::aStarData_s* aStarData) {
  ml::mlVecSetLength(pos, dir, kStepLength);
  *pos += *base;
  const bool found = astar::aStarDataPPGetClosestNodeToPosition(aStarData, pos, node);
  pos->y = 0.0f;
  return found ? 1u : 0u;
}
DETIP_NATIVE(sub_8255EF38, meGetNodeInDirection);

// meStep(out, blocked, dir, data, surfaces, node, turn, unused, size): one step of a trace along a wall from node: the
// node ahead along dir (16 on), else the one a quarter turn away (by -pi / 2 times turn), else the one behind; the
// first that is clear and has a blocked node beside it (meStepForwards, which writes that one to blocked) is written
// to out, dir turning with it. Nonzero when the trace stepped.
uint32_t meStep(int32_t* out, int32_t* blocked, ml::mlVec* dir, const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaces, int32_t node, float turn, [[maybe_unused]] float unused, float size) {
  const astar::aStarNodeData_s* entry = NodeOf(aStarData, node);
  const ml::mlVec base{entry->position.x, 0.0f, entry->position.z};
  int32_t found = 0;
  ml::mlVec turned;
  ml::mlVec ahead;

  // Straight on.
  meGetNodeInDirection(&found, &turned, &base, dir, aStarData);
  int32_t next = found;
  if (supportPinataAStarIsNodeBlocked(aStarData, next, node, surfaces, size) == 0) {
    const uint32_t stepped = meStepForwards(dir, blocked, &turned, next, dir, aStarData, surfaces, turn, kStepLength, size);
    if (stepped != 0) {
      *out = next;
    }
    return stepped;
  }

  // A quarter turn, then half a turn round: each found from the turned direction.
  for (const bool quarter : {true, false}) {
    ml::mlVecRotateYaw(&turned, dir, quarter ? turn * kMinusQuarterTurn : kHalfTurn);
    meGetNodeInDirection(&found, &ahead, &base, &turned, aStarData);
    next = found;
    if (supportPinataAStarIsNodeBlocked(aStarData, next, node, surfaces, size) != 0) {
      if (quarter) {
        continue;
      }
      return 0;
    }
    const uint32_t stepped = meStepForwards(dir, blocked, &ahead, next, &turned, aStarData, surfaces, turn, kStepLength, size);
    if (stepped == 0) {
      return 0;
    }
    *out = next;
    *dir = turned;
    return stepped;
  }
  return 0;
}
DETIP_NATIVE(sub_8255EB30, meStep);

// supportPinataAStarTraceBlocked(data, nodesA, nodesB, inst, from, to, steps, size): the blocked stretch between two
// close positions traced: when from's node is open (not solid for the search's surfaces, unoccupied, roomy enough for
// size) and to's node, within 16, is blocked, both are listed (from in the list at nodesA, to in the one at nodesB,
// each made or emptied first), then two traces run from from's node along the blockage, left and right, for up to
// steps steps each, every new node and the blocked node beside it listed. Returns 1 when traced, else 0.
uint32_t supportPinataAStarTraceBlocked(astar::aStarData_s* aStarData, astar::aStarNodeList_s** nodesA, astar::aStarNodeList_s** nodesB, const astar::aStarInst_s* inst, const ml::mlVec* from, const ml::mlVec* to, uint32_t steps, float size) {
  const astar::aStarSurfaceTable_s* surfaces = &inst->surfaces;
  int32_t nodeIndex = 0;
  ResetNodeList(aStarData, nodesA);
  ResetNodeList(aStarData, nodesB);
  astar::aStarDataPPGetClosestNodeToPosition(aStarData, from, &nodeIndex);
  const int32_t fromNode = nodeIndex;
  if (astar::aStarDataIsSolid(aStarData, fromNode, surfaces)) {
    return 0;
  }
  const astar::aStarNodeData_s* fromEntry = NodeOf(aStarData, fromNode);
  if (IsOccupied(fromEntry)) {
    return 0;
  }
  if (IsTooSmall(fromEntry, size)) {
    return 0;
  }
  astar::aStarDataPPGetClosestNodeToPosition(aStarData, to, &nodeIndex);
  const int32_t toNode = nodeIndex;
  if (supportPinataAStarIsNodeBlocked(aStarData, toNode, fromNode, surfaces, size) == 0) {
    return 0;
  }
  const astar::aStarNodeData_s* a = NodeOf(aStarData, fromNode);
  const astar::aStarNodeData_s* b = NodeOf(aStarData, toNode);
  const float dx = b->position.x - a->position.x;
  const float dz = b->position.z - a->position.z;
  const float dx2 = dx * dx;
  const float dz2 = dz * dz;
  if (dx2 + dz2 > kMaxTraceDistanceSquared) {
    return 0;
  }
  SetListUnit(ds::dsList2Insert(&(*nodesA)->nodeList), fromNode);
  AppendNode(*nodesB, toNode);
  const float inverse = ml::mlFastInvSqrt(dx2 + dz2);
  const ml::mlVec dir{inverse * dx, inverse * 0.0f, dz * inverse};
  TraceHead left{fromNode, -1, dir};
  ml::mlVecRotateYaw(&left.dir, &left.dir, kMinusQuarterTurn);
  TraceHead right{fromNode, -1, dir};
  ml::mlVecRotateYaw(&right.dir, &right.dir, kQuarterTurn);
  if (steps == 0) {
    return 1;
  }

  bool leftGoing = true;
  bool rightGoing = true;
  int32_t leftNode = left.node;
  int32_t rightNode = right.node;
  // A new node of a trace and the blocked node beside it listed, unless the first list has the node already.
  const auto list = [&](const TraceHead& head, int32_t node) {
    if (ListHolds(*nodesA, node)) {
      return;
    }
    AppendNode(*nodesA, node);
    AppendNode(*nodesB, head.blocked);
  };
  for (uint32_t step = steps; step != 0; --step) {
    if (leftGoing) {
      leftGoing = Step(&left, aStarData, surfaces, leftNode, kLeft, size) != 0;
      leftNode = left.node;
      if (leftGoing) {
        list(left, leftNode);
      }
    }
    if (rightGoing) {
      rightGoing = Step(&right, aStarData, surfaces, rightNode, kRight, size) != 0;
      rightNode = right.node;
      if (rightGoing) {
        list(right, rightNode);
      }
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8255E788, supportPinataAStarTraceBlocked);

}  // namespace detip::native::support

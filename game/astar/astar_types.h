#pragma once

// astar, the path finder, native (stage 2): the structs of stage 1 game/astar/astar_types.h on host types.
//
// An aStarData_s is a graph of nodes (one per grid cell) with a table of functions for the kind of graph; retail only
// builds the "PP" kind (two layers of square cells: a base grid and an overlay grid offset by half a cell). An
// aStarInst_s runs a search over one, an aStarPath_s list holds the result. Same names, fields and order as the guest
// structs, little endian, a guest pointer a Ptr and a guest function pointer an Fn (native_ptr.h), so in 32 bit pointer
// mode every size is the guest's (checked below).

#include <cstdint>

#include "game/ds/ds_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::astar {

using ml::mlVec;

struct aStarData_s;
struct aStarNodeData_s;
struct aStarDataGetNodeSuccessorContextIn_s;

// The type id aStarDataAlloc gives the PP graph (aStarData_s.type).
inline constexpr uint32_t kDataTypePP = 3;

// What the grab iterators call for each node they visit: callback(data, node, position, context), where position is a
// copy of the node's position (or the query position for the fallback node). The line iterator returns what the last
// call returned.
using aStarDataIteratorFunc = uint32_t (*)(const aStarData_s* data, int32_t node, const mlVec* position, void* context);

using aStarDataFreeFunc = void (*)(aStarData_s* data);
using aStarDataSetNodePositionFunc = void (*)(aStarData_s* data, int32_t node, const mlVec* position);
using aStarDataSetNodeRadiusFunc = void (*)(aStarData_s* data, int32_t node, float radius);
using aStarDataNodeSuccessorFunc = aStarNodeData_s* (*)(const aStarDataGetNodeSuccessorContextIn_s* in, float* cost, int32_t* successor, int32_t* direction);
using aStarDataPathCostEstimateFunc = float (*)(const aStarData_s* data, int32_t from, int32_t to);
using aStarDataPathCostEstimateFromPosFunc = float (*)(const aStarData_s* data, const mlVec* position, int32_t node);
using aStarDataNodesConnectedFunc = bool (*)(const aStarData_s* data, int32_t from, int32_t to);
using aStarDataClosestNodeToPosFunc = bool (*)(const aStarData_s* data, const mlVec* position, int32_t* node);
using aStarDataDonutIteratorFunc = void (*)(const aStarData_s* data, const mlVec* centre, float innerRadius, float outerRadius, aStarDataIteratorFunc callback, void* context);
using aStarDataXZBoxIteratorFunc = void (*)(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context);
using aStarDataLineIteratorFunc = uint32_t (*)(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context);

// aStarDataVirtualFuncs_s: what a kind of graph does differently.
struct aStarDataVirtualFuncs_s {
  Fn<aStarDataFreeFunc> freeFn;
  Fn<aStarDataSetNodePositionFunc> setNodePositionFn;
  Fn<aStarDataSetNodeRadiusFunc> setNodeRadiusFn;
  Fn<aStarDataNodeSuccessorFunc> nodeSuccessorFn;
  Fn<aStarDataPathCostEstimateFunc> pathCostEstimateFn;
  Fn<aStarDataPathCostEstimateFromPosFunc> pathCostEstimateFromPosFn;
  Fn<aStarDataNodesConnectedFunc> nodesConnectedFn;
  Fn<aStarDataClosestNodeToPosFunc> closestNodeToPosFn;
  Fn<aStarDataDonutIteratorFunc> donutIteratorFn;
  Fn<aStarDataXZBoxIteratorFunc> xzBoxIteratorFn;
  Fn<aStarDataLineIteratorFunc> lineIteratorFn;
};

// aStarData_s: the graph header; the nodes follow the kind's own header in the same allocation.
struct aStarData_s {
  uint32_t type;  // kDataTypePP
  int32_t numberOfNodes;
  uint32_t nodeStride;  // bytes per node
  uint32_t dataStride;  // bytes of the header, up to the first node
  float heuristicScalar;
  Ptr<uint8_t> nodes;  // the first node (byte arithmetic by nodeStride)
  uint16_t uniqueLinkIdCounter;
  uint8_t unknown_1A[2];
  aStarDataVirtualFuncs_s virtualFns;
};

// aStarNodeData_s flags: bit fields from the low bit up.
inline constexpr uint32_t kNodeConfinedShift = 0;               // 1 bit
inline constexpr uint32_t kNodeDeadEndShift = 1;                // 1 bit
inline constexpr uint32_t kNodeSeeThroughShift = 2;             // 1 bit
inline constexpr uint32_t kNodeSolidCountShift = 3;             // 4 bits
inline constexpr uint32_t kNodePartialOccupancyCountShift = 7;  // 4 bits
inline constexpr uint32_t kNodeOccupancyCountShift = 11;        // 5 bits

// aStarNodeData_s flags2, from the low bit up.
inline constexpr uint32_t kNodeCameraSolidShift = 0;          // 1 bit
inline constexpr uint32_t kNodeForceVisibilityShift = 1;      // 1 bit
inline constexpr uint32_t kNodeDisabledShift = 2;             // 1 bit
inline constexpr uint32_t kNodeScratchShift = 3;              // 1 bit
inline constexpr uint32_t kNodeNotPlayerSeethroughShift = 4;  // 4 bits

// aStarNodeData_s: what every kind of node starts with.
struct aStarNodeData_s {
  mlVec position;
  uint16_t flags;  // kNode...Shift bit fields
  uint8_t flags2;  // kNode...Shift bit fields
  uint8_t unknown_0F;
  float radius;
  float freeSpaceRadius;
  float extraCostScale;
  uint8_t surface;
  uint8_t overrideSurface;  // used instead of surface when not 0
  uint16_t nodeId;          // the node's index
  uint8_t connectionMask;   // one bit per neighbour direction
  uint8_t unknown_21[3];
};

// aStarDataPP_s: the two layer grid graph. Layer 1 is the base grid of numberOfNodesBaseX by numberOfNodesBaseZ cells,
// layer 2 the overlay grid, one cell smaller each way and offset by nodeRadius, whose nodes follow the base nodes.
struct aStarDataPP_s {
  aStarData_s data;
  int32_t numberOfNodesBaseX;
  int32_t numberOfNodesBaseZ;
  float numberOfNodesBaseXFloat;
  float numberOfNodesBaseZFloat;
  int32_t numberOfNodesBase;
  float numberOfNodesBaseFloat;
  int32_t numberOfNodesOverlayX;
  int32_t numberOfNodesOverlayZ;
  float numberOfNodesOverlayXFloat;
  float nodeSize;
  float nodeRadius;  // half the node size
  float minBaseX;
  float minBaseZ;
  float minOverlayX;
  float minOverlayZ;
};

// aStarNodeDataPP_s: a PP node. The radius constraints are 5 bit counts (6 for the tenth) packed from the top bit down
// (kPPRadiusConstraints).
struct aStarNodeDataPP_s {
  aStarNodeData_s nodeData;
  uint32_t radiusConstraints1To6;
  uint32_t radiusConstraints7To10;
};

// aStarData2D_s: the single layer grid graph; retail keeps only its serialisation and never reads its own fields.
struct aStarData2D_s {
  aStarData_s data;
  uint8_t unknown_48[0x14];
};

// aStarNodeData2D_s: a 2D node, thirteen radius constraints of 4 and 5 bits (aStarNodeData2D_Serialise).
struct aStarNodeData2D_s {
  aStarNodeData_s nodeData;
  uint32_t radiusConstraints1To13;  // 1 to 6, then 13 in the low bits
  uint32_t radiusConstraints7To12;
};

// Where a radius constraint count sits in its node: which of the two constraint words, its shift and its width.
struct aStarRadiusConstraintBits_s {
  uint32_t word;  // 0 for radiusConstraints1To6, 1 for radiusConstraints7To10
  uint32_t shift;
  uint32_t width;
};

// The ten radius constraints of a PP node, radiusConstraint1 first.
inline constexpr aStarRadiusConstraintBits_s kPPRadiusConstraints[10] = {
    {0, 27, 5}, {0, 22, 5}, {0, 17, 5}, {0, 12, 5}, {0, 7, 5}, {0, 2, 5}, {1, 27, 5}, {1, 22, 5}, {1, 17, 5}, {1, 11, 6},
};

// aStarSurfaceTable_s: what each surface costs to cross, indexed by aStarNodeData_s.surface; a cost of 0 means the
// surface is solid. The transition mask has a bit per ordered pair of surfaces (from * 27 + to) whose crossing costs
// transitionCost more.
struct aStarSurfaceTable_s {
  float costs[27];
  Ptr<ds::dsBitArray_s> transitionMask;  // or null
  float transitionCost;
};

// aStarDataGetNodeSuccessorContextIn_s: the query of a successor search. The switches are guest words.
struct aStarDataGetNodeSuccessorContextIn_s {
  Ptr<const aStarData_s> data;
  int32_t node;
  uint32_t checkConnectivity;
  uint32_t allowSolid;
  uint32_t extraCostSolid;
  uint32_t excludeDiagonalsAcrossSolid;
  uint32_t allowOccupied;
  uint32_t surfacesAffectedBy;  // SurfaceTypeMask_e, all bits by default
  Ptr<const aStarSurfaceTable_s> surfaceTable;
  Ptr<const void> queryInfo;  // aStarQueryInfo_s, not read by retail
  uint32_t requiresFreeSpaceTest;
  float freeSpaceRadius;
  uint32_t isSurfaceTransitionCostEnabled;
};

// aStarNodeInst_s: a search's state for one node. openNode comes first, so a node state and its link are at the same
// address.
struct aStarNodeInst_s {
  ds::dsLinkedListNode_s openNode;
  int16_t parent;  // the parent's node plus one, 0 for none
  int16_t node;    // the node's index
  float costFromStart;
  float costToGoal;
  float totalCost;
  uint16_t closed;
  uint8_t unknown_1A[2];
};

// aStarInst_s: one path search over a graph. The open list's sentinel comes first, so a search and its sentinel are at
// the same address.
struct aStarInst_s {
  ds::dsLinkedListNode_s openListSentinel;
  int32_t numberOfNodes;
  Ptr<aStarNodeInst_s> nodeInstances;  // [numberOfNodes]
  Ptr<aStarData_s> data;
  Ptr<ds::dsList_s> path;  // of aStarPathUnit_s, or null
  int32_t destinationNode;
  int32_t currentNode;
  float maxNodesPerSec;
  float clock;
  uint32_t status;  // 3 once a path is found
  uint32_t valid;
  int32_t numberOfPathFixups;
  aStarSurfaceTable_s surfaces;
  uint32_t previousCalls[20];  // aStarHistory_s: the ticks of the last 20 searches
  int32_t currentCallIndex;
  uint32_t disableHistory;
};

// aStarNodeListUnit_s: one entry of a node list, the node in the top 15 bits and a partial flag in the low bit.
inline constexpr uint32_t kNodeListUnitNodeShift = 1;

// aStarNodeList_s: a list of nodes of one graph, 2 byte aStarNodeListUnit_s blocks.
struct aStarNodeList_s {
  ds::dsList2_s nodeList;
  Ptr<aStarData_s> data;
};

// aStarPathUnit_s: one point of a path.
struct aStarPathUnit_s {
  int32_t node;
  mlVec position;
  float radius;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(aStarDataVirtualFuncs_s) == 0x2C && sizeof(aStarData_s) == 0x48 && sizeof(aStarDataPP_s) == 0x84 && sizeof(aStarSurfaceTable_s) == 0x74);
static_assert(sizeof(aStarDataGetNodeSuccessorContextIn_s) == 0x34 && sizeof(aStarInst_s) == 0x100 && sizeof(aStarNodeList_s) == 0x18);
static_assert(sizeof(aStarNodeInst_s) == 0x1C && sizeof(aStarData2D_s) == 0x5C);
#endif
static_assert(sizeof(aStarNodeData_s) == 0x24 && sizeof(aStarNodeDataPP_s) == 0x2C && sizeof(aStarNodeData2D_s) == 0x2C && sizeof(aStarPathUnit_s) == 0x14);

}  // namespace detip::native::astar

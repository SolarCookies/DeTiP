// astar_data, native: path finding graphs: allocation, and the node tests common to every kind of graph.

#include <cstdint>
#include <cstring>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "core/native.h"

namespace detip::native::astar {

namespace {

constexpr float kDefaultHeuristicScalar = 2.0f;  // 0x820E6F80
constexpr float kSolidSurfaceCost = 0.0f;        // 0x8215C724
constexpr float kFreeSpaceTestRadius = 8.0f;     // 0x82152408: radii above this need the free space test

bool IsSurfaceSolid(const aStarSurfaceTable_s* surfaceTable, uint8_t surface) {
  return surfaceTable->costs[surface] == kSolidSurfaceCost;
}

// aStarDataInitGetNodeSuccessorContextInDefaults, inlined: a connectivity query of one node with every other test off.
aStarDataGetNodeSuccessorContextIn_s SuccessorContext(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable, float freeSpaceRadius) {
  aStarDataGetNodeSuccessorContextIn_s context;
  context.data = data;
  context.node = node;
  context.checkConnectivity = 1;
  context.allowSolid = 0;
  context.extraCostSolid = 0;
  context.excludeDiagonalsAcrossSolid = 0;
  context.allowOccupied = 0;
  context.surfacesAffectedBy = 0xFFFFFFFFu;
  context.surfaceTable = surfaceTable;
  context.queryInfo = nullptr;
  context.requiresFreeSpaceTest = freeSpaceRadius > kFreeSpaceTestRadius ? 1u : 0u;
  context.freeSpaceRadius = freeSpaceRadius;
  context.isSurfaceTransitionCostEnabled = 0;
  if (surfaceTable != nullptr) {
    context.isSurfaceTransitionCostEnabled = surfaceTable->transitionMask ? 1u : 0u;
  }
  return context;
}

// aStarDataPPGetNodeSuccessor on the query from the first direction: true when the node has no successor at all.
bool HasNoSuccessor(const aStarDataGetNodeSuccessorContextIn_s* context) {
  float cost;
  int32_t successor;
  int32_t direction = 0;
  return aStarDataPPGetNodeSuccessor(context, &cost, &successor, &direction) == nullptr;
}

}  // namespace

// aStarDataAlloc(type, dataSize, nodeDataSize, numberOfNodes, heuristicScalar, virtualFns): a cleared graph with its
// header and node array, each node numbered. Its only caller is aStarDataPPAlloc, and retail has the PP values built
// in: a type 3 header of 0x84 bytes, 0x2C byte nodes, a heuristic scalar of 2 and the PP functions; the arguments are
// not read. Null when out of memory. The original sizes the block as numberOfNodes + 3 nodes, its header being three
// nodes' worth (0x84); natively the header is larger than that in 64 bit mode, so the block is the header and the
// nodes by their own sizes (three nodes' worth would leave the last nodes written past the block).
aStarData_s* aStarDataAlloc(int32_t type, int32_t dataSize, int32_t nodeDataSize, int32_t numberOfNodes, float heuristicScalar, const aStarDataVirtualFuncs_s* virtualFns) {
  const uint32_t bytes = static_cast<uint32_t>(sizeof(aStarDataPP_s) + static_cast<uint32_t>(numberOfNodes) * sizeof(aStarNodeDataPP_s));
  uint8_t* const block = static_cast<uint8_t*>(gl::glMemAllocCleared(bytes));
  if (block == nullptr) {
    return nullptr;
  }
  aStarData_s* data = reinterpret_cast<aStarData_s*>(block);
  data->numberOfNodes = numberOfNodes;
  data->uniqueLinkIdCounter = 0;
  data->type = kDataTypePP;
  data->heuristicScalar = kDefaultHeuristicScalar;
  data->nodes = block + sizeof(aStarDataPP_s);
  data->dataStride = sizeof(aStarDataPP_s);
  data->nodeStride = sizeof(aStarNodeDataPP_s);
  for (int32_t i = 0; i < numberOfNodes; ++i) {
    Node(data, i)->nodeId = static_cast<uint16_t>(i);
  }
  data->virtualFns = *aStarDataPPVirtualFuncs();
  return data;
}
DETIP_NATIVE(sub_821D6CE8, aStarDataAlloc);

// aStarDataClone(data): a copy of the graph and its nodes, or null when out of memory.
aStarData_s* aStarDataClone(const aStarData_s* data) {
  const uint32_t size = data->nodeStride * static_cast<uint32_t>(data->numberOfNodes) + data->dataStride;
  uint8_t* const block = static_cast<uint8_t*>(gl::glMemAllocCleared(size));
  if (block == nullptr) {
    return nullptr;
  }
  if (size != 0 && block != reinterpret_cast<const uint8_t*>(data)) {
    std::memcpy(block, data, size);
  }
  aStarData_s* clone = reinterpret_cast<aStarData_s*>(block);
  clone->nodes = block + clone->dataStride;
  return clone;
}
DETIP_NATIVE(sub_821D6DD0, aStarDataClone);

// aStarDataIsSolid(data, node, surfaceTable): true when something solid sits on the node or, with a table, its surface
// costs 0.
bool aStarDataIsSolid(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable) {
  const aStarNodeData_s* node_data = Node(data, node);
  if (SolidCount(node_data) != 0) {
    return true;
  }
  if (surfaceTable == nullptr) {
    return false;
  }
  return IsSurfaceSolid(surfaceTable, SurfaceOf(node_data));
}
DETIP_NATIVE(sub_821D6E68, aStarDataIsSolid);

// aStarDataIsNodeClear(data, node, surfaceTable): true when the node is neither solid (aStarDataIsSolid) nor occupied.
bool aStarDataIsNodeClear(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable) {
  const aStarNodeData_s* node_data = Node(data, node);
  if (SolidCount(node_data) != 0) {
    return false;
  }
  if (surfaceTable != nullptr && IsSurfaceSolid(surfaceTable, SurfaceOf(node_data))) {
    return false;
  }
  return OccupancyCount(node_data) == 0;
}
DETIP_NATIVE(sub_821D6ED8, aStarDataIsNodeClear);

// aStarDataGetSurfacePtr(node): the surface the node counts as, its override when it has one (beta name).
uint8_t aStarDataGetSurfacePtr(const aStarNodeData_s* node) {
  return SurfaceOf(node);
}
DETIP_NATIVE(sub_821D6F48, aStarDataGetSurfacePtr);

// aStarDataIsNodeIsolated(data, node, surfaceTable, freeSpaceRadius, checkClosedDoor, excludeDiagonalsAcrossSolid):
// true when no neighbour can be reached from the node. Retail ignores checkClosedDoor.
bool aStarDataIsNodeIsolated(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable, float freeSpaceRadius, uint32_t checkClosedDoor, uint32_t excludeDiagonalsAcrossSolid) {
  aStarDataGetNodeSuccessorContextIn_s context = SuccessorContext(data, node, surfaceTable, freeSpaceRadius);
  context.excludeDiagonalsAcrossSolid = excludeDiagonalsAcrossSolid;
  return HasNoSuccessor(&context);
}
DETIP_NATIVE(sub_821D6F60, aStarDataIsNodeIsolated);

// aStarDataIsNodeIsolatedSolidOnly(data, node, surfaceTable, freeSpaceRadius): aStarDataIsNodeIsolated counting only
// solid nodes as blocking: occupied nodes are allowed, diagonals across solid ones are not.
bool aStarDataIsNodeIsolatedSolidOnly(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable, float freeSpaceRadius) {
  aStarDataGetNodeSuccessorContextIn_s context = SuccessorContext(data, node, surfaceTable, freeSpaceRadius);
  context.excludeDiagonalsAcrossSolid = 1;
  context.allowOccupied = 1;
  return HasNoSuccessor(&context);
}
DETIP_NATIVE(sub_821D7010, aStarDataIsNodeIsolatedSolidOnly);

// aStarData_Serialise(stream, data): only uniqueLinkIdCounter of the header is saved. Returns 1.
int32_t aStarData_Serialise(serialise::serialiseStream_s* stream, aStarData_s* data) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarData_s));
  RWShort(stream, &data->uniqueLinkIdCounter, "uniqueLinkIdCounter");
  return 1;
}
DETIP_NATIVE(sub_821D70C0, aStarData_Serialise);

// aStarNodeData_Serialise(stream, node): the position, every flag bit field, the radii, the surfaces, the id and the
// connection mask. Returns 1.
int32_t aStarNodeData_Serialise(serialise::serialiseStream_s* stream, aStarNodeData_s* node) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarNodeData_s));
  RWStructure(stream, &node->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  SerialiseBits(stream, &node->flags, kNodeOccupancyCountShift, 5, "occupancyCount");
  SerialiseBits(stream, &node->flags, kNodePartialOccupancyCountShift, 4, "partialOccupancyCount");
  SerialiseBits(stream, &node->flags, kNodeSolidCountShift, 4, "solidCount");
  SerialiseBits(stream, &node->flags, kNodeSeeThroughShift, 1, "seeThrough");
  SerialiseBits(stream, &node->flags, kNodeDeadEndShift, 1, "deadEnd");
  SerialiseBits(stream, &node->flags, kNodeConfinedShift, 1, "confined");
  SerialiseBits(stream, &node->flags2, kNodeNotPlayerSeethroughShift, 4, "notPlayerSeethrough");
  SerialiseBits(stream, &node->flags2, kNodeScratchShift, 1, "scratch");
  SerialiseBits(stream, &node->flags2, kNodeDisabledShift, 1, "disabled");
  SerialiseBits(stream, &node->flags2, kNodeForceVisibilityShift, 1, "forceVisibility");
  SerialiseBits(stream, &node->flags2, kNodeCameraSolidShift, 1, "cameraSolid");
  RWFloat(stream, &node->radius, "radius");
  RWFloat(stream, &node->freeSpaceRadius, "freeSpaceRadius");
  RWFloat(stream, &node->extraCostScale, "extraCostScale");
  RWByte(stream, &node->surface, "surface");
  RWByte(stream, &node->overrideSurface, "overrideSurface");
  RWShort(stream, &node->nodeId, "nodeId");
  RWByte(stream, &node->connectionMask, "connectionMask");
  return 1;
}
DETIP_NATIVE(sub_821D7158, aStarNodeData_Serialise);

}  // namespace detip::native::astar

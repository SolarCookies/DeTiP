// scene_pinata_astar_pp, native: the pinata garden's proximity maps on the two layer path finder graph (aStarDataPP_s):
// each solid node adds a weight to the proximity counts of the nodes around it, from tables of weights over a block of
// cells. The nodes whose counts change are marked dirty (a bit per node and a list) for the flush into the graph's free
// space radii. Also the workspace's set up over the scene's graph, with the garden's safety borders while it is made.

#include <bit>
#include <cstdint>
#include <cstdlib>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_astar_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

using astar::aStarData_s;
using astar::aStarDataPP_s;
using astar::aStarNodeDataPP_s;

// The layers of the graph (aStarDataPP_s): the base grid and the overlay grid, whose nodes follow the base nodes.
constexpr uint32_t kLayerBase = 1;
constexpr uint32_t kLayerOverlay = 2;

// The connection masks of a layer change to each diagonal side, and of a step to each straight neighbour.
constexpr uint32_t kConnection256 = 0x100;
constexpr uint32_t kConnection512 = 0x200;
constexpr uint32_t kConnection1024 = 0x400;
constexpr uint32_t kConnection2048 = 0x800;

// The dirty node list's first room (blocks of a node index) and the graph's node lists' unit (aStarNodeListUnit_s:
// the node above a flag bit that marks the unit unused).
constexpr int32_t kDirtyListRoom = 512;
constexpr uint16_t kUnitUnused = 1;

// The serialise manager's stage from which a save is being loaded; before it the garden is being made.
constexpr int32_t kStageLoading = 2;

// The safety border rings of each grid.
constexpr uint32_t kSafetyRingsBase = 3;
constexpr uint32_t kSafetyRingsOverlay = 2;

// The guest's weight tables and level radii (0x820DA134). The overlay radii end with the four words after the table in
// the XEX (13, 12, 11 and 10 as floats' bits), which levels 7 to 10 of an overlay node read.
const scenePinataAStarPPTables_s kTables = {
    .edge = {1, 2, 4, 2, 3, 5, 4, 5, 6},
    .standard = {10, 8, 7, 6, 7, 8, 10, 8, 5, 4, 3, 4, 5, 8, 7, 4, 2, 1, 2, 4, 7, 6, 3, 1, 0, 1, 3, 6, 7, 4, 2, 1, 2, 4, 7, 8, 5, 4, 3, 4, 5, 8, 10, 8, 7, 6, 7, 8, 10},
    .layerChange256 = {4, 2, 1, 5, 3, 2, 6, 5, 4},
    .a = {6, 3, 1, 1, 1, 3, 6, 8, 5, 4, 3, 4, 5, 8, 10, 8, 7, 6, 7, 8, 10},
    .layerChange512 = {1, 2, 4, 2, 3, 5, 4, 5, 6},
    .step4 = {6, 3, 1, 1, 1, 3, 6, 8, 5, 4, 3, 4, 5, 8, 10, 8, 7, 6, 7, 8, 10},
    .layerChange1024 = {6, 5, 4, 5, 3, 2, 4, 2, 1},
    .step3 = {10, 8, 7, 6, 7, 8, 10, 8, 5, 4, 3, 4, 5, 8, 6, 3, 1, 1, 1, 3, 6},
    .layerChange2048 = {4, 5, 6, 2, 3, 5, 1, 2, 4},
    .step2 = {6, 8, 10, 3, 5, 8, 1, 4, 7, 1, 3, 6, 1, 4, 7, 3, 5, 8, 6, 8, 10},
    .b = {4, 2, 1, 2, 4, 5, 3, 2, 3, 5, 6, 5, 4, 5, 6},
    .step1 = {10, 8, 6, 8, 5, 3, 7, 4, 1, 6, 3, 1, 7, 4, 1, 8, 5, 3, 10, 8, 6},
    .neighbour4 = {4, 2, 1, 2, 4, 5, 3, 2, 3, 5, 6, 5, 4, 5, 6},
    .neighbour8 = {6, 5, 4, 5, 6, 5, 3, 2, 3, 5, 4, 2, 1, 2, 4},
    .neighbour2 = {4, 5, 6, 2, 3, 5, 1, 2, 4, 2, 3, 5, 4, 5, 6},
    .neighbour1 = {6, 5, 4, 5, 3, 2, 4, 2, 1, 5, 3, 2, 6, 5, 4},
    .safetyBase = {1, 3, 6},
    .safetyOverlay = {2, 4},
    .radiusBase = {std::bit_cast<float>(0x00000000u), std::bit_cast<float>(0x41000000u), std::bit_cast<float>(0x413504F3u), std::bit_cast<float>(0x41C00000u), std::bit_cast<float>(0x41CA62C2u), std::bit_cast<float>(0x4207C3B6u), std::bit_cast<float>(0x42200000u), std::bit_cast<float>(0x42232B2Bu), std::bit_cast<float>(0x423A9728u), std::bit_cast<float>(0x42600000u), std::bit_cast<float>(0x42624630u)},
    .radiusOverlay = {std::bit_cast<float>(0x00000000u), std::bit_cast<float>(0x41000000u), std::bit_cast<float>(0x41800000u), std::bit_cast<float>(0x41B504F3u), std::bit_cast<float>(0x42000000u), std::bit_cast<float>(0x420F1BBDu), std::bit_cast<float>(0x423504F3u), std::bit_cast<float>(0x0000000Du), std::bit_cast<float>(0x0000000Cu), std::bit_cast<float>(0x0000000Bu), std::bit_cast<float>(0x0000000Au)},
};

// The arena copy of the tables, which the workspace's table pointers point into.
scenePinataAStarPPTables_s* TablesObject() {
  static scenePinataAStarPPTables_s* const tables = New<scenePinataAStarPPTables_s>(kTables);
  return tables;
}

// The graph as the two layer grid it is.
const aStarDataPP_s* PP(const aStarData_s* data) {
  return reinterpret_cast<const aStarDataPP_s*>(data);
}

// The graph of the workspace: the scene's A* workspace's data.
const aStarData_s* GraphOf(const scenePinataAStarPPWorkspace_s* pp) {
  return pp->sceneAStar->data;
}

// a + b and a * b + c as the original's 32 bit add and mullw, wrapping instead of overflowing.
int32_t Add(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

int32_t MulAdd(int32_t a, int32_t b, int32_t c) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b) + static_cast<uint32_t>(c));
}

// divw with the traps the compiler put after it (twllei on a zero divisor, twlgei on INT32_MIN / -1): either stops the
// program, as the guest's trap does.
int32_t DivideWord(int32_t dividend, int32_t divisor) {
  if (divisor == 0 || (dividend == INT32_MIN && divisor == -1)) {
    std::abort();
  }
  return dividend / divisor;
}

struct Cell {
  int32_t x;
  int32_t z;
};

// A grid index split into its column and row by the row width.
Cell SplitIndex(int32_t index, int32_t width) {
  const int32_t z = DivideWord(index, width);
  const int32_t x = static_cast<int32_t>(static_cast<uint32_t>(index) - static_cast<uint32_t>(z) * static_cast<uint32_t>(width));
  return {x, z};
}

// A node split into its cell, as the original inlines aStarDataPPGetNodeXZ: base nodes by the base grid's width, the
// overlay nodes after them by the overlay grid's.
Cell SplitNode(const aStarData_s* data, int32_t node) {
  const aStarDataPP_s* const pp = PP(data);
  const bool onBase = node < pp->numberOfNodesBase;
  return SplitIndex(onBase ? node : Add(node, -pp->numberOfNodesBase), onBase ? pp->numberOfNodesBaseX : pp->numberOfNodesOverlayX);
}

// The node of a cell on a layer, -1 when the layer has neither bit.
int32_t IndexOnLayer(const aStarData_s* data, uint32_t layer, int32_t x, int32_t z) {
  const aStarDataPP_s* const pp = PP(data);
  if ((layer & kLayerBase) != 0) {
    return MulAdd(pp->numberOfNodesBaseX, z, x);
  }
  if ((layer & kLayerOverlay) != 0) {
    return Add(MulAdd(pp->numberOfNodesOverlayX, z, pp->numberOfNodesBase), x);
  }
  return -1;
}

// aStarDataPPGetNodeXZ: a node's cell and layer.
struct NodeCell {
  int32_t x;
  int32_t z;
  uint32_t layer;
};

NodeCell GetNodeXZ(const aStarData_s* data, int32_t node) {
  NodeCell cell{};
  astar::aStarDataPPGetNodeXZ(data, node, &cell.x, &cell.z, &cell.layer);
  return cell;
}

// A block of cells: rows zFrom to zTo and columns xFrom to xTo, both inclusive.
struct Block {
  int32_t zFrom;
  int32_t zTo;
  int32_t xFrom;
  int32_t xTo;
};

// The block's cells given the table's weights in turn, row by row from the block's first cell on `layer`; after each
// row `rowSkip` takes the index to the next row (the original's own row width less the block's, from whichever grid
// size it read). An empty row range does nothing, an empty column range only moves the index.
void ApplyBlock(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, uint32_t layer, const Block& block, int32_t rowSkip, const uint32_t* table, uint32_t increment) {
  int32_t node = IndexOnLayer(data, layer, block.xFrom, block.zFrom);
  if (block.zFrom > block.zTo) {
    return;
  }
  uint32_t weight = 0;
  uint32_t rows = static_cast<uint32_t>(block.zTo) - static_cast<uint32_t>(block.zFrom) + 1;
  do {
    if (!(block.xFrom > block.xTo)) {
      uint32_t columns = static_cast<uint32_t>(block.xTo) - static_cast<uint32_t>(block.xFrom) + 1;
      const uint32_t* entry = table + weight;
      weight += columns;
      do {
        meApplyProximityMapStandard(pp, data, node, *entry, increment);
        node = Add(node, 1);
        ++entry;
      } while (--columns != 0);
    }
    node = Add(node, rowSkip);
  } while (--rows != 0);
}

// The node's free space radius in `graph` set from its proximity level in `data` (0 for none), as the dirty node flush
// does.
void SetFreeSpaceRadius(aStarData_s* graph, const aStarData_s* data, int32_t node) {
  const uint32_t level = _sceneMainPinataAStarPPFlushDirtyNodesToAStar(data, node);
  float radius = 0.0f;
  if (level != 0) {
    const scenePinataAStarPPTables_s* const tables = scenePinataAStarPPGetTables();
    radius = node < PP(graph)->numberOfNodesBase ? tables->radiusBase[level] : tables->radiusOverlay[level];
  }
  astar::Node(graph, node)->freeSpaceRadius = radius;
}

// Two border cells given the ring's amount and their radii set again.
void ApplyBorderPair(aStarData_s* graph, const aStarData_s* data, int32_t first, int32_t second, uint32_t amount) {
  astar::aStarDataPPProximityCountIncrement(data, first, amount);
  astar::aStarDataPPProximityCountIncrement(data, second, amount);
  SetFreeSpaceRadius(graph, data, first);
  SetFreeSpaceRadius(graph, data, second);
}

}  // namespace

// The guest's weight tables (constant data at 0x820DA134) as an arena object made on first use, since the workspace
// points at four of them (native only).
const scenePinataAStarPPTables_s* scenePinataAStarPPGetTables() {
  return TablesObject();
}

// meApplyProximityMapSafetyBorder(pp, layer, sizeX, sizeZ, table, rings, graph, data): the grid's edge made a wall of
// proximity: for each ring from the edge in, the table's amount on the cells of the near and far rows, then of the
// near and far columns, each cell's free space radius set from its new level. Retail quirk: each ring's rows run from
// column 0 and its columns from row 0, one cell shorter per ring at the far end only. pp is not read.
void meApplyProximityMapSafetyBorder([[maybe_unused]] scenePinataAStarPPWorkspace_s* pp, uint32_t layer, int32_t sizeX, int32_t sizeZ, const uint32_t* table, uint32_t rings, aStarData_s* graph, const aStarData_s* data) {
  for (uint32_t ring = 0; ring < rings; ++ring) {
    const uint32_t amount = table[ring];
    const int32_t last = Add(Add(sizeX, -1), -static_cast<int32_t>(ring));
    const int32_t farRow = Add(Add(sizeZ, -sizeX), last);
    for (int32_t column = 0; column <= last; ++column) {
      ApplyBorderPair(graph, data, IndexOnLayer(data, layer, column, static_cast<int32_t>(ring)), IndexOnLayer(data, layer, column, farRow), amount);
    }
  }
  for (uint32_t ring = 0; ring < rings; ++ring) {
    const uint32_t amount = table[ring];
    const int32_t last = Add(Add(sizeZ, -1), -static_cast<int32_t>(ring));
    const int32_t farColumn = Add(Add(sizeX, -sizeZ), last);
    for (int32_t row = 0; row <= last; ++row) {
      ApplyBorderPair(graph, data, IndexOnLayer(data, layer, static_cast<int32_t>(ring), row), IndexOnLayer(data, layer, farColumn, row), amount);
    }
  }
}
DETIP_NATIVE(sub_8253CAE8, meApplyProximityMapSafetyBorder);

// _sceneMainPinataAStarPPFlushDirtyNodesToAStar(data, node) (IDA's name; what it does: the node's proximity level): the
// first of its ten radius constraint counts that is not 0, counted from 1; 0 when all are.
uint32_t _sceneMainPinataAStarPPFlushDirtyNodesToAStar(const aStarData_s* data, int32_t node) {
  const aStarNodeDataPP_s* const nodeData = astar::Node<aStarNodeDataPP_s>(data, node);
  constexpr uint32_t kFirstMasks[] = {0xF8000000u, 0x07C00000u, 0x003E0000u, 0x0001F000u, 0x00000F80u, 0x0000007Cu};
  for (uint32_t i = 0; i < 6; ++i) {
    if ((nodeData->radiusConstraints1To6 & kFirstMasks[i]) != 0) {
      return i + 1;
    }
  }
  constexpr uint32_t kSecondMasks[] = {0xF8000000u, 0x07C00000u, 0x003E0000u, 0x0001F800u};
  for (uint32_t i = 0; i < 4; ++i) {
    if ((nodeData->radiusConstraints7To10 & kSecondMasks[i]) != 0) {
      return i + 7;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821D4958, _sceneMainPinataAStarPPFlushDirtyNodesToAStar);

// meApplyProximityMapStandard(pp, data, node, amount, increment): the node's proximity count raised or lowered by the
// amount, and the node marked dirty (its bit set and the node added to the dirty list) unless it already is. An amount
// of 0 does nothing.
void meApplyProximityMapStandard(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, uint32_t amount, uint32_t increment) {
  if (amount == 0) {
    return;
  }
  if (increment != 0) {
    astar::aStarDataPPProximityCountIncrement(data, node, amount);
  } else {
    astar::aStarDataPPProximityCountDecrement(data, node, amount);
  }
  uint8_t* const byte = pp->dirtyBits->base.get() + (static_cast<uint32_t>(node) >> 3);
  const uint8_t mask = static_cast<uint8_t>(1u << (static_cast<uint32_t>(node) & 7));
  if ((*byte & mask) != 0) {
    return;
  }
  *byte = static_cast<uint8_t>(*byte | mask);
  *static_cast<int32_t*>(ds::dsListInsert(&pp->dirtyList)) = node;
}
DETIP_NATIVE(sub_8253C8A0, meApplyProximityMapStandard);

// _sceneMainPinataAStarPPDirtyNodeList(pp, data, node, increment): the standard 7 by 7 proximity map around the node
// applied. Retail quirk: the row skip is taken from the base grid's depth, not its width.
void _sceneMainPinataAStarPPDirtyNodeList(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, uint32_t increment) {
  const int32_t baseZ = PP(data)->numberOfNodesBaseZ;
  const NodeCell cell = GetNodeXZ(data, node);
  const Block block{Add(cell.z, -3), Add(cell.z, 3), Add(cell.x, -3), Add(cell.x, 3)};
  ApplyBlock(pp, data, cell.layer, block, Add(baseZ, -7), scenePinataAStarPPGetTables()->standard, increment);
}
DETIP_NATIVE(sub_8253B880, _sceneMainPinataAStarPPDirtyNodeList);

// meApplyProximityMapStep(pp, data, node, direction, increment) (name proposed): the strip of the proximity map a node
// gains or loses on the side of a step in one of four directions (1 to 4); other directions do nothing.
void meApplyProximityMapStep(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, uint32_t direction, uint32_t increment) {
  const int32_t baseZ = PP(data)->numberOfNodesBaseZ;
  if (direction - 1 > 3) {
    return;
  }
  const scenePinataAStarPPTables_s* const tables = scenePinataAStarPPGetTables();
  const NodeCell cell = GetNodeXZ(data, node);
  const int32_t x = cell.x;
  const int32_t z = cell.z;
  switch (direction) {
    case 1:
      ApplyBlock(pp, data, cell.layer, {Add(z, -3), Add(z, 3), Add(x, -2), x}, Add(baseZ, -3), tables->step1, increment);
      break;
    case 2:
      ApplyBlock(pp, data, cell.layer, {Add(z, -3), Add(z, 3), x, Add(x, 2)}, Add(baseZ, -3), tables->step2, increment);
      break;
    case 3:
      ApplyBlock(pp, data, cell.layer, {Add(z, -2), z, Add(x, -3), Add(x, 3)}, Add(baseZ, -7), tables->step3, increment);
      break;
    default:
      ApplyBlock(pp, data, cell.layer, {z, Add(z, 2), Add(x, -3), Add(x, 3)}, Add(baseZ, -7), tables->step4, increment);
      break;
  }
}
DETIP_NATIVE(sub_8253B990, meApplyProximityMapStep);

// meApplyProximityMapLayerChangeAtEdge(pp, data, node, from, increment) (name proposed): for a layer change from `from`
// to an overlay node near the grid's edge, the workspace's 3 by 3 edge table over the overlay cells from the node away
// from `from` (the direction by the connection mask), each cell only when it is on the overlay grid. A row off the grid
// ends the map.
void meApplyProximityMapLayerChangeAtEdge(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, int32_t from, uint32_t increment) {
  const uint32_t mask = astar::aStarDataPPGetConnectionMaskFromNodeIndices(data, from, node);
  int32_t stepX = 1;
  const int32_t overlayZ = PP(data)->numberOfNodesOverlayZ;
  int32_t stepZ = 1;
  const int32_t overlayX = PP(data)->numberOfNodesOverlayX;
  const Cell cell = SplitNode(data, node);
  switch (mask) {
    case kConnection256:
      stepX = -1;
      stepZ = 1;
      break;
    case kConnection512:
      stepZ = 1;
      stepX = 1;
      break;
    case kConnection1024:
      stepX = -1;
      stepZ = -1;
      break;
    case kConnection2048:
      stepZ = -1;
      stepX = 1;
      break;
    default:
      break;
  }
  const uint32_t* const table = static_cast<const uint32_t*>(pp->proximityTables[kPinataAStarTableEdge].get());
  int32_t z = cell.z;
  uint32_t rowWeights = 0;
  for (int32_t row = 0; row < 3; ++row) {
    if (z < 0 || !(z < overlayZ)) {
      return;
    }
    uint32_t weight = rowWeights;
    rowWeights += 3;
    int32_t x = cell.x;
    for (int32_t column = 0; column < 3; ++column) {
      if (!(x < 0) && x < overlayX) {
        const int32_t target = Add(MulAdd(z, PP(data)->numberOfNodesOverlayX, PP(data)->numberOfNodesBase), x);
        meApplyProximityMapStandard(pp, data, target, table[weight], increment);
      }
      x = Add(x, stepX);
      ++weight;
    }
    z = Add(z, stepZ);
  }
}
DETIP_NATIVE(sub_8253BEE8, meApplyProximityMapLayerChangeAtEdge);

// meApplyProximityMapLayerChange(pp, data, node, from, increment) (name proposed): for a layer change from `from` to
// the node, the 3 by 3 block of the node's cells on the side the connection mask names, with that side's table.
void meApplyProximityMapLayerChange(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, int32_t from, uint32_t increment) {
  const uint32_t mask = astar::aStarDataPPGetConnectionMaskFromNodeIndices(data, from, node);
  const int32_t rowSkip = Add(PP(data)->numberOfNodesOverlayZ, -3);
  const scenePinataAStarPPTables_s* const tables = scenePinataAStarPPGetTables();
  switch (mask) {
    case kConnection512: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {cell.z, Add(cell.z, 2), cell.x, Add(cell.x, 2)}, rowSkip, tables->layerChange512, increment);
      break;
    }
    case kConnection256: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {cell.z, Add(cell.z, 2), Add(cell.x, -2), cell.x}, rowSkip, tables->layerChange256, increment);
      break;
    }
    case kConnection1024: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {Add(cell.z, -2), cell.z, Add(cell.x, -2), cell.x}, rowSkip, tables->layerChange1024, increment);
      break;
    }
    case kConnection2048: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {Add(cell.z, -2), cell.z, cell.x, Add(cell.x, 2)}, rowSkip, tables->layerChange2048, increment);
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_8253C088, meApplyProximityMapLayerChange);

// meApplyProximityMapNeighbour(pp, data, node, neighbour, increment) (name proposed): for a step from the node to a
// straight neighbour (connection mask 1, 2, 4 or 8), the half of the 5 by 5 map on that side.
void meApplyProximityMapNeighbour(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, int32_t neighbour, uint32_t increment) {
  const int32_t overlayZ = PP(data)->numberOfNodesOverlayZ;
  const uint32_t mask = astar::aStarDataPPGetConnectionMaskFromNodeIndices(data, node, neighbour);
  const scenePinataAStarPPTables_s* const tables = scenePinataAStarPPGetTables();
  switch (mask) {
    case 1: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {Add(cell.z, -2), Add(cell.z, 2), Add(cell.x, -2), cell.x}, Add(overlayZ, -3), tables->neighbour1, increment);
      break;
    }
    case 2: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {Add(cell.z, -2), Add(cell.z, 2), cell.x, Add(cell.x, 2)}, Add(overlayZ, -3), tables->neighbour2, increment);
      break;
    }
    case 4: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {cell.z, Add(cell.z, 2), Add(cell.x, -2), Add(cell.x, 2)}, Add(overlayZ, -5), tables->neighbour4, increment);
      break;
    }
    case 8: {
      const NodeCell cell = GetNodeXZ(data, node);
      ApplyBlock(pp, data, cell.layer, {Add(cell.z, -2), cell.z, Add(cell.x, -2), Add(cell.x, 2)}, Add(overlayZ, -5), tables->neighbour8, increment);
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_8253C478, meApplyProximityMapNeighbour);

// meApplyProximityMapLayerChanges(pp, data, node, increment) (name proposed): the layer change maps of the node's four
// other layer successors; within four cells of the grid's edge the edge variant. Retail quirk: both the column and the
// row are tested against the base grid's width.
void meApplyProximityMapLayerChanges(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, uint32_t increment) {
  const int32_t baseX = PP(data)->numberOfNodesBaseX;
  const Cell cell = SplitNode(data, node);
  int32_t successors[4];
  astar::aStarDataPPGetLayerChangeSuccessors(data, cell.x, cell.z, kLayerBase, successors);
  const bool nearEdge = Add(cell.x, -4) < 0 || !(Add(cell.x, 4) < baseX) || Add(cell.z, -4) < 0 || !(Add(cell.z, 4) < baseX);
  for (const int32_t successor : successors) {
    if (successor == -1) {
      continue;
    }
    if (nearEdge) {
      meApplyProximityMapLayerChangeAtEdge(pp, data, successor, node, increment);
    } else {
      meApplyProximityMapLayerChange(pp, data, successor, node, increment);
    }
  }
}
DETIP_NATIVE(sub_8253BD88, meApplyProximityMapLayerChanges);

// meInitialiseFreespaceForAStarSafetyHits(pp): when the garden's background has safety hits, the safety borders of
// both layers applied, then the proximity maps of every solid base node, and the dirty nodes flushed into the graph.
void meInitialiseFreespaceForAStarSafetyHits(scenePinataAStarPPWorkspace_s* pp) {
  avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(pp->scene);
  const int32_t overlayX = pp->numNodesOverlayX;
  const int32_t overlayZ = pp->numNodesOverlayZ;
  if (pinatabg::pinatabgHasAStarSafetyHits(background) == 0) {
    return;
  }
  aStarData_s* const data = pp->sceneAStar->data;
  const scenePinataAStarPPTables_s* const tables = scenePinataAStarPPGetTables();
  meApplyProximityMapSafetyBorder(pp, kLayerBase, pp->numNodesBaseX, pp->numNodesBaseZ, tables->safetyBase, kSafetyRingsBase, data, data);
  meApplyProximityMapSafetyBorder(pp, kLayerOverlay, overlayX, overlayZ, tables->safetyOverlay, kSafetyRingsOverlay, data, data);
  const int32_t baseNodes = PP(data)->numberOfNodesBase;
  astar::aStarNodeList_s* const solid = static_cast<astar::aStarNodeList_s*>(gl::glMemAlloc(sizeof(astar::aStarNodeList_s)));
  ds::dsList2ConstructX(&solid->nodeList, static_cast<int32_t>(sizeof(uint16_t)), baseNodes, 0);
  solid->data = data;
  for (int32_t i = 0; i < baseNodes; ++i) {
    if (astar::SolidCount(astar::Node(data, i)) != 0) {
      *static_cast<uint16_t*>(ds::dsList2Insert(&solid->nodeList)) = static_cast<uint16_t>(static_cast<uint32_t>(i) << astar::kNodeListUnitNodeShift);
    }
  }
  const uint16_t* const end = reinterpret_cast<const uint16_t*>(solid->nodeList.top.get());
  for (const uint16_t* unit = reinterpret_cast<const uint16_t*>(solid->nodeList.base.get()); unit < end; ++unit) {
    if ((*unit & kUnitUnused) != 0) {
      continue;
    }
    const aStarData_s* const current = GraphOf(pp);
    const int32_t node = *unit >> astar::kNodeListUnitNodeShift;
    if (node < PP(current)->numberOfNodesBase) {
      meApplyProximityMapOwnLayer(pp, current, node, 1);
      meApplyProximityMapLayerChanges(pp, current, node, 1);
    }
  }
  sceneMainPinataAStarFlushDirtyNodesToAStar(pp);
  ds::dsList2Destruct(&solid->nodeList);
  gl::glMemFree(solid);
}
DETIP_NATIVE(sub_8253C948, meInitialiseFreespaceForAStarSafetyHits);

// _scenePinataAStarPPInit(aStar, scene): the workspace set up over the scene's graph: every node's free space radius
// cleared, the dirty bits and the dirty node list (room for 512) made, the grid sizes and the weight tables kept; while
// the garden is being made the safety hits shape the free space; then an empty node list of the graph.
void _scenePinataAStarPPInit(scenePinataAStarPPWorkspace_s* aStar, app::appScene_s* scene) {
  aStar->scene = scene;
  aStar->sceneAStar = &scene->aStar;
  aStarData_s* const data = scene->aStar.data;
  const int32_t count = data->numberOfNodes;
  aStar->numberOfNodes = count;
  if (count > 0) {
    int32_t i = 0;
    do {
      astar::Node(data, i)->freeSpaceRadius = 0.0f;
      ++i;
    } while (i < aStar->numberOfNodes);
  }
  // The original inlines dsBitArrayAlloc and dsListAllocX.
  aStar->dirtyBits = ds::dsBitArrayAlloc(static_cast<uint32_t>(aStar->numberOfNodes));
  aStar->dirtyList = ds::dsListAllocX(static_cast<int32_t>(sizeof(int32_t)), kDirtyListRoom);
  const aStarData_s* const graph = GraphOf(aStar);
  astar::aStarDataPPGetNumberOfNodesXZ(graph, kLayerBase, &aStar->numNodesBaseX, &aStar->numNodesBaseZ);
  astar::aStarDataPPGetNumberOfNodesXZ(graph, kLayerOverlay, &aStar->numNodesOverlayX, &aStar->numNodesOverlayZ);
  scenePinataAStarPPTables_s* const tables = TablesObject();
  aStar->proximityTables[kPinataAStarTableStandard] = tables->standard;
  aStar->proximityTables[kPinataAStarTableA] = tables->a;
  aStar->proximityTables[kPinataAStarTableEdge] = tables->edge;
  aStar->proximityTables[kPinataAStarTableB] = tables->b;
  if (serialise::serialiseManagerGetStage() < kStageLoading) {
    meInitialiseFreespaceForAStarSafetyHits(aStar);
  }
  astar::aStarNodeList_s* const nodeList = static_cast<astar::aStarNodeList_s*>(gl::glMemAlloc(sizeof(astar::aStarNodeList_s)));
  ds::dsList2ConstructX(&nodeList->nodeList, static_cast<int32_t>(sizeof(uint16_t)), aStar->numberOfNodes, 0);
  nodeList->data = data;
  aStar->nodeList = nodeList;
}
DETIP_NATIVE(sub_8253CE48, _scenePinataAStarPPInit);

}  // namespace detip::native::scene

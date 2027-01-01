// astar_data_pp, native: the two layer grid graph: a base grid of square cells and an overlay grid offset by half a
// cell, with links between the layers.

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::astar {

namespace {

namespace fpu = ml::fpu;

constexpr float kHeuristicScalar = 2.0f;                                         // 0x820E6F80
constexpr float kEdgeMargin = std::bit_cast<float>(0x38D1B717u);                // 0x82161404: 1e-4, kept inside the grid's edge
constexpr float kExtraCost = 5.0f;                                               // 0x820E6E90: a successor's cost for occupied or solid ground
constexpr float kSquareRootOfTwo = std::bit_cast<float>(0x3FB504F3u);           // 0x821617A0
constexpr float kBoxMargin = std::bit_cast<float>(0x3C23D70Au);                 // 0x820E62A4: 0.01
constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0: 0.49999999

constexpr uint32_t kLayerBase = 1;
constexpr uint32_t kLayerOverlay = 2;

// The first successor direction that changes layer; there are 8 in layer and 4 to the other layer.
constexpr int32_t kFirstLayerChangeDirection = 8;
constexpr int32_t kNumberOfDirections = 12;

struct Offset {
  int32_t x;
  int32_t z;
};

// The eight neighbours in a layer, by direction (0x82109FF0). A node's connectionMask has one bit per direction.
constexpr Offset kSuccessorOffsets[8] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}, {-1, 1}, {1, 1}, {-1, -1}, {1, -1}};

// The four cells of the other layer a cell touches, by direction minus 8: from a base cell up to the overlay
// (0x8210A030) and from an overlay cell down to the base (0x8210A050).
constexpr Offset kFromBaseOffsets[4] = {{-1, 0}, {0, 0}, {-1, -1}, {0, -1}};
constexpr Offset kFromOverlayOffsets[4] = {{0, 1}, {1, 1}, {0, 0}, {1, 0}};

// The two cells a diagonal step passes between, by direction (0x8210A070; the straight directions have none).
struct DiagonalCells {
  Offset first;
  Offset second;
};
constexpr DiagonalCells kDiagonalCells[8] = {
    {}, {}, {}, {}, {{0, 1}, {-1, 0}}, {{0, 1}, {1, 0}}, {{0, -1}, {-1, 0}}, {{0, -1}, {1, 0}},
};

const aStarDataPP_s* PP(const aStarData_s* data) {
  return reinterpret_cast<const aStarDataPP_s*>(data);
}

// divw with the traps the compiler put after each pair of divisions by the row width (twllei on a zero divisor, twlgei
// on INT_MIN / -1): either stops the program, as the guest's trap does.
int32_t DivideWord(int32_t dividend, int32_t divisor) {
  if (divisor == 0 || (dividend == INT_MIN && divisor == -1)) {
    std::abort();
  }
  return dividend / divisor;
}

// A node index split into its cell (the column and the row of a grid `width` cells wide), as the original inlines it.
Offset SplitIndex(int32_t index, int32_t width) {
  const int32_t z = DivideWord(index, width);
  const int32_t x = static_cast<int32_t>(static_cast<uint32_t>(index) - static_cast<uint32_t>(z) * static_cast<uint32_t>(width));
  return {x, z};
}

// The node index of a cell on a layer, as the original inlines it; -1 when the layer has neither bit.
int32_t IndexOnLayer(const aStarDataPP_s* pp, uint32_t layer, int32_t x, int32_t z) {
  if ((layer & kLayerBase) != 0) {
    return pp->numberOfNodesBaseX * z + x;
  }
  if ((layer & kLayerOverlay) != 0) {
    return pp->numberOfNodesOverlayX * z + pp->numberOfNodesBase + x;
  }
  return -1;
}

// The direction of a step between two neighbours of a layer, or -1 when they are no neighbours.
int32_t DirectionOf(int32_t dx, int32_t dz) {
  for (int32_t direction = 0; direction < 8; ++direction) {
    if (kSuccessorOffsets[direction].x == dx && kSuccessorOffsets[direction].z == dz) {
      return direction;
    }
  }
  return -1;
}

// abs as the original does it: the negation of INT_MIN stays INT_MIN.
int32_t WrappingAbs(int32_t value) {
  return value < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(value)) : value;
}

// One radius constraint count of a PP node, changed by delta and wrapped to its width.
void AddToRadiusConstraint(aStarNodeDataPP_s* node, uint32_t radiusConstraint, uint32_t delta) {
  const aStarRadiusConstraintBits_s& bits = kPPRadiusConstraints[radiusConstraint];
  uint32_t& word = bits.word == 0 ? node->radiusConstraints1To6 : node->radiusConstraints7To10;
  SetBits(word, bits.shift, bits.width, GetBits(word, bits.shift, bits.width) + delta);
}

// slw: value shifted left by the low six bits of amount, 0 from 32 on.
uint32_t ShiftLeftWord(uint32_t value, uint32_t amount) {
  amount &= 0x3F;
  return amount >= 32 ? 0u : value << amount;
}

// The squared length of an x and z pair.
float LengthSquaredXZ(float x, float z) {
  return x * x + z * z;
}

// A cell coordinate of an offset from a grid's corner: offset / nodeSize in double, less just under a half, rounded to
// an integer and back to float (fctid, fcfid, frsp).
float CellOf(float offset, float nodeSize) {
  return static_cast<float>(fpu::ConvertToInt64(static_cast<double>(offset) / static_cast<double>(nodeSize) - kJustUnderHalf));
}

// A node's position copied, then callback(data, node, copy, context). Returns what the callback returns.
uint32_t GrabNode(const aStarData_s* data, int32_t node, aStarDataIteratorFunc callback, void* context) {
  const mlVec& position = Node(data, node)->position;
  const mlVec copy = position;
  return callback(data, node, &copy, context);
}

// The free function of the PP graph: nullsub_1 (0x8249E9D0), shared by many tables.
void FreeNothing(aStarData_s*) {}

}  // namespace

// The aStarDataVirtualFuncs_s of the PP graph (0x82113B94), which aStarDataAlloc copies into every graph.
const aStarDataVirtualFuncs_s* aStarDataPPVirtualFuncs() {
  static const aStarDataVirtualFuncs_s functions = {
      FreeNothing,
      _aStarDataPPSetNodePosition,
      _aStarDataPPSetNodeRadius,
      aStarDataPPGetNodeSuccessor,
      _aStarDataPPPathCostEstimate,
      _aStarDataPPPathCostEstimateFromPos,
      _aStarDataPPAreNodesConnected,
      aStarDataPPGetClosestNodeToPosition,
      aStarDataPPDonutGrabIterator,
      _aStarDataPPXZBoxGrabIterator,
      j_meLineGrabBothLayersIterator,
  };
  return &functions;
}

// aStarDataPPAlloc(numberOfNodesX, numberOfNodesZ, min, nodeSize): a PP graph of numberOfNodesX by numberOfNodesZ base
// cells from min (x and z) and the overlay cells between them. Every node gets the cell's radius, a cost scale of 1 and
// every connection; the result is not checked for a failed allocation.
aStarData_s* aStarDataPPAlloc(int32_t numberOfNodesX, int32_t numberOfNodesZ, const mlVec* min, float nodeSize) {
  const int32_t overlay_x = numberOfNodesX - 1;
  const int32_t overlay_z = numberOfNodesZ - 1;
  const int32_t base = numberOfNodesX * numberOfNodesZ;
  const int32_t total = overlay_z * overlay_x + base;
  aStarDataPP_s* pp = reinterpret_cast<aStarDataPP_s*>(aStarDataAlloc(kDataTypePP, sizeof(aStarDataPP_s), sizeof(aStarNodeDataPP_s), total, kHeuristicScalar, aStarDataPPVirtualFuncs()));
  pp->minBaseX = min->x;
  pp->nodeSize = nodeSize;
  const float radius = nodeSize * 0.5f;
  pp->nodeRadius = radius;
  pp->minBaseZ = min->z;
  pp->numberOfNodesBaseX = numberOfNodesX;
  pp->numberOfNodesBaseZ = numberOfNodesZ;
  pp->numberOfNodesBase = base;
  pp->numberOfNodesOverlayXFloat = static_cast<float>(overlay_x);
  pp->numberOfNodesBaseXFloat = static_cast<float>(numberOfNodesX);
  pp->numberOfNodesBaseZFloat = static_cast<float>(numberOfNodesZ);
  pp->numberOfNodesBaseFloat = static_cast<float>(base);
  pp->minOverlayX = min->x + radius;
  pp->minOverlayZ = min->z + radius;
  pp->numberOfNodesOverlayX = overlay_x;
  pp->numberOfNodesOverlayZ = overlay_z;
  for (int32_t i = 0; i < total; ++i) {
    aStarNodeDataPP_s* node = Node<aStarNodeDataPP_s>(&pp->data, i);
    node->nodeData.extraCostScale = 1.0f;
    node->nodeData.connectionMask = 0xFF;
    node->nodeData.radius = radius;
  }
  return &pp->data;
}
DETIP_NATIVE(sub_821D3D68, aStarDataPPAlloc);

// aStarDataPPGetNumberOfNodesXZ(data, layerMask, numberOfNodesX, numberOfNodesZ): the cells across and down of the
// layers in layerMask, added up.
void aStarDataPPGetNumberOfNodesXZ(const aStarData_s* data, uint32_t layerMask, int32_t* numberOfNodesX, int32_t* numberOfNodesZ) {
  const aStarDataPP_s* pp = PP(data);
  *numberOfNodesX = 0;
  *numberOfNodesZ = 0;
  if ((layerMask & kLayerBase) != 0) {
    *numberOfNodesX += pp->numberOfNodesBaseX;
    *numberOfNodesZ += pp->numberOfNodesBaseZ;
  }
  if ((layerMask & kLayerOverlay) != 0) {
    *numberOfNodesX += pp->numberOfNodesOverlayX;
    *numberOfNodesZ += pp->numberOfNodesOverlayZ;
  }
}
DETIP_NATIVE(sub_821D3F50, aStarDataPPGetNumberOfNodesXZ);

// aStarDataPPGetNodeXZ(data, node, x, z, layer): the cell of a node and, when layer is given, its layer (1 base, 2
// overlay).
void aStarDataPPGetNodeXZ(const aStarData_s* data, int32_t node, int32_t* x, int32_t* z, uint32_t* layer) {
  const aStarDataPP_s* pp = PP(data);
  const int32_t base = pp->numberOfNodesBase;
  const bool on_base = node < base;
  const Offset cell = SplitIndex(on_base ? node : node - base, on_base ? pp->numberOfNodesBaseX : pp->numberOfNodesOverlayX);
  *x = cell.x;
  *z = cell.z;
  if (layer != nullptr) {
    *layer = on_base ? kLayerBase : kLayerOverlay;
  }
}
DETIP_NATIVE(sub_821D3FB8, aStarDataPPGetNodeXZ);

// aStarDataPPGetConnectionMaskFromNodeIndices(data, from, to): the connectionMask bit of the step from one node to the
// other: a neighbour direction on the same layer, a layer change direction between layers. 0 when they do not touch.
uint32_t aStarDataPPGetConnectionMaskFromNodeIndices(const aStarData_s* data, int32_t from, int32_t to) {
  const aStarDataPP_s* pp = PP(data);
  const int32_t base = pp->numberOfNodesBase;
  const Offset from_cell = from < base ? SplitIndex(from, pp->numberOfNodesBaseX) : SplitIndex(from - base, pp->numberOfNodesOverlayX);
  const uint32_t from_layer = from < base ? kLayerBase : kLayerOverlay;
  const uint32_t to_layer = to < base ? kLayerBase : kLayerOverlay;
  if (from_layer == to_layer) {
    const Offset to_cell = to < base ? SplitIndex(to, pp->numberOfNodesBaseX) : SplitIndex(to - base, pp->numberOfNodesOverlayX);
    const int32_t dx = from_cell.x - to_cell.x;
    const int32_t dz = from_cell.z - to_cell.z;
    if (dx < -1 || dx > 1 || dz < -1 || dz > 1) {
      return 0;
    }
    const int32_t direction = DirectionOf(dx, dz);
    return direction < 0 ? 0u : 1u << direction;
  }
  for (int32_t direction = kFirstLayerChangeDirection; direction < kNumberOfDirections; ++direction) {
    int32_t x;
    int32_t z;
    uint32_t layer;
    if (!meGetSuccessorXZ(data, from_cell.x, from_cell.z, from_layer, direction, &x, &z, &layer)) {
      continue;
    }
    if (to == IndexOnLayer(pp, layer, x, z)) {
      return 1u << direction;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821D4530, aStarDataPPGetConnectionMaskFromNodeIndices);

// _aStarDataPPAreNodesConnected(data, from, to): true for the same node, for neighbours on a layer when from's
// connectionMask has the direction, and for cells of the two layers that touch.
bool _aStarDataPPAreNodesConnected(const aStarData_s* data, int32_t from, int32_t to) {
  if (from == to) {
    return true;
  }
  int32_t from_x;
  int32_t from_z;
  uint32_t from_layer;
  int32_t to_x;
  int32_t to_z;
  uint32_t to_layer;
  aStarDataPPGetNodeXZ(data, from, &from_x, &from_z, &from_layer);
  aStarDataPPGetNodeXZ(data, to, &to_x, &to_z, &to_layer);
  if (from_layer == to_layer) {
    const int32_t dx = to_x - from_x;
    const int32_t dz = to_z - from_z;
    if (WrappingAbs(dx) > 1 || WrappingAbs(dz) > 1) {
      return false;
    }
    const int32_t direction = DirectionOf(dx, dz);
    const uint32_t bit = direction < 0 ? 0u : 1u << direction;
    return (Node(data, from)->connectionMask & bit) != 0;
  }
  // Step from the base cell to the overlay cell.
  const bool from_is_base = from_layer == kLayerBase;
  const int32_t base_x = from_is_base ? from_x : to_x;
  const int32_t base_z = from_is_base ? from_z : to_z;
  const int32_t overlay_x = from_is_base ? to_x : from_x;
  const int32_t overlay_z = from_is_base ? to_z : from_z;
  for (int32_t direction = kFirstLayerChangeDirection; direction < kNumberOfDirections; ++direction) {
    int32_t x;
    int32_t z;
    uint32_t layer;
    if (!meGetSuccessorXZ(data, base_x, base_z, kLayerBase, direction, &x, &z, &layer)) {
      continue;
    }
    if (x == overlay_x && z == overlay_z) {
      return true;
    }
  }
  return false;
}
DETIP_NATIVE(sub_821D47B8, _aStarDataPPAreNodesConnected);

// aStarDataPPGetLayerChangeSuccessors(data, x, z, layer, successors): the four nodes of the other layer the cell
// touches, -1 for those off the grid.
void aStarDataPPGetLayerChangeSuccessors(const aStarData_s* data, int32_t x, int32_t z, uint32_t layer, int32_t* successors) {
  const aStarDataPP_s* pp = PP(data);
  for (int32_t direction = kFirstLayerChangeDirection; direction < kNumberOfDirections; ++direction, ++successors) {
    int32_t successor_x;
    int32_t successor_z;
    uint32_t successor_layer;
    if (!meGetSuccessorXZ(data, x, z, layer, direction, &successor_x, &successor_z, &successor_layer)) {
      *successors = -1;
      continue;
    }
    *successors = IndexOnLayer(pp, successor_layer, successor_x, successor_z);
  }
}
DETIP_NATIVE(sub_821D4A40, aStarDataPPGetLayerChangeSuccessors);

// aStarDataPPGetClosestNodeToPositionForceLayer(data, layer, position, node): the node of the given layer whose cell
// holds the position, clamped to the grid. A layer other than 1 or 2 gives node 0, after a search with the layers' cell
// count across (aStarDataPPGetNumberOfNodesXZ) read as a float for the grid's origin, as the original does. True when
// the position was inside
// the grid without clamping (meGetClosestNodeToPositionOnLayer's result, which meLineGrabBothLayersIterator tests).
bool aStarDataPPGetClosestNodeToPositionForceLayer(const aStarData_s* data, uint32_t layer, const mlVec* position, int32_t* node) {
  const aStarDataPP_s* pp = PP(data);
  int32_t number_of_nodes_x;
  int32_t number_of_nodes_z;
  aStarDataPPGetNumberOfNodesXZ(data, layer, &number_of_nodes_x, &number_of_nodes_z);
  float min_x;
  float min_z;
  if (layer == kLayerBase) {
    min_x = pp->minBaseX;
    min_z = pp->minBaseZ;
  } else if (layer == kLayerOverlay) {
    min_x = pp->minOverlayX;
    min_z = pp->minOverlayZ;
  } else {
    min_x = std::bit_cast<float>(number_of_nodes_x);
    min_z = min_x;
  }
  int32_t x;
  int32_t z;
  const bool inside = meGetClosestNodeToPositionOnLayer(position, pp->nodeSize, min_x, min_z, number_of_nodes_x, number_of_nodes_z, &x, &z);
  if (layer == kLayerBase) {
    *node = pp->numberOfNodesBaseX * z + x;
  } else if (layer == kLayerOverlay) {
    *node = pp->numberOfNodesOverlayX * z + pp->numberOfNodesBase + x;
  } else {
    *node = 0;
  }
  return inside;
}
DETIP_NATIVE(sub_821D4B10, aStarDataPPGetClosestNodeToPositionForceLayer);

// aStarDataPPProximityCountIncrement(data, node, radiusConstraint): one more user of radius constraint 1 to 10 of the
// node, wrapping at the field's width. Other constraints do nothing.
void aStarDataPPProximityCountIncrement(const aStarData_s* data, int32_t node, uint32_t radiusConstraint) {
  aStarNodeDataPP_s* node_data = Node<aStarNodeDataPP_s>(data, node);
  if (radiusConstraint - 1u > 9u) {
    return;
  }
  AddToRadiusConstraint(node_data, radiusConstraint - 1u, 1u);
}
DETIP_NATIVE(sub_821D4BE0, aStarDataPPProximityCountIncrement);

// aStarDataPPProximityCountDecrement(data, node, radiusConstraint): one user less, as the increment.
void aStarDataPPProximityCountDecrement(const aStarData_s* data, int32_t node, uint32_t radiusConstraint) {
  aStarNodeDataPP_s* node_data = Node<aStarNodeDataPP_s>(data, node);
  if (radiusConstraint - 1u > 9u) {
    return;
  }
  AddToRadiusConstraint(node_data, radiusConstraint - 1u, 0xFFFFFFFFu);
}
DETIP_NATIVE(sub_821D4D30, aStarDataPPProximityCountDecrement);

// _aStarDataPPSetNodeRadius(data, node, radius).
void _aStarDataPPSetNodeRadius(aStarData_s* data, int32_t node, float radius) {
  Node(data, node)->radius = radius;
}
DETIP_NATIVE(sub_821D4EF8, _aStarDataPPSetNodeRadius);

// _aStarDataPPSetNodePosition(data, node, position).
void _aStarDataPPSetNodePosition(aStarData_s* data, int32_t node, const mlVec* position) {
  aStarNodeData_s* node_data = Node(data, node);
  node_data->position = *position;
}
DETIP_NATIVE(sub_821D4F10, _aStarDataPPSetNodePosition);

// _aStarDataPPPathCostEstimate(data, from, to): the distance between two nodes as the vector code measures it
// (VectorDistance), scaled by the graph's heuristic scalar.
float _aStarDataPPPathCostEstimate(const aStarData_s* data, int32_t from, int32_t to) {
  const float scalar = data->heuristicScalar;
  return scalar * Distance(Node(data, from)->position, Node(data, to)->position);
}
DETIP_NATIVE(sub_821D4E80, _aStarDataPPPathCostEstimate);

// _aStarDataPPPathCostEstimateFromPos(data, position, node): the distance from the position to the node, scaled by the
// graph's heuristic scalar.
float _aStarDataPPPathCostEstimateFromPos(const aStarData_s* data, const mlVec* position, int32_t node) {
  const aStarNodeData_s* node_data = Node(data, node);
  const float distance_squared = DistanceSq(node_data->position, *position);
  return std::sqrt(distance_squared) * data->heuristicScalar;
}
DETIP_NATIVE(sub_821D4F40, _aStarDataPPPathCostEstimateFromPos);

// _aStarDataPPXZBoxGrabIterator(data, from, to, callback, context): callback(data, node, position, context) for every
// node of both layers whose cell the box between from and to (on x and z) covers, the box shrunk by a little more than
// half a cell on each side, or less when it is too small for that. When it covers none, callback gets the node closest
// to from, with from as the position.
void _aStarDataPPXZBoxGrabIterator(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context) {
  const aStarDataPP_s* pp = PP(data);
  mlVec corners[4];
  corners[2].y = to->y;
  corners[3].y = to->y;
  float margin_z = pp->nodeSize * 0.5f + kBoxMargin;
  corners[0].y = from->y;
  corners[1].y = from->y;
  const float both_margins = margin_z * 2.0f;
  float margin_x = margin_z;
  const float size_x = to->x - from->x;
  if (!(size_x - both_margins > 0.5f)) {
    const float half_less_half = size_x * 0.5f - 0.5f;
    margin_x = std::max(0.0f, half_less_half);
  }
  corners[1].x = from->x + margin_x;
  corners[0].x = margin_x + from->x;
  corners[2].x = to->x - margin_x;
  corners[3].x = to->x - margin_x;
  const float size_z = to->z - from->z;
  if (!(size_z - both_margins > 0.5f)) {
    const float half_less_half = size_z * 0.5f - 0.5f;
    margin_z = std::max(0.0f, half_less_half);
  }
  corners[0].z = from->z + margin_z;
  corners[3].z = margin_z + from->z;
  corners[1].z = to->z - margin_z;
  corners[2].z = to->z - margin_z;
  int32_t min_x;
  int32_t max_x;
  int32_t min_z;
  int32_t max_z;
  meGetNodeXZExtentsOnLayer(data, pp->minBaseX, pp->minBaseZ, pp->numberOfNodesBaseX, pp->numberOfNodesBaseZ, corners, &min_x, &max_x, &min_z, &max_z);
  const bool found_base = meXZBoxGrabLayerIterator(data, kLayerBase, min_x, min_z, max_x, max_z, callback, context);
  meGetNodeXZExtentsOnLayer(data, pp->minOverlayX, pp->minOverlayZ, pp->numberOfNodesOverlayX, pp->numberOfNodesOverlayZ, corners, &min_x, &max_x, &min_z, &max_z);
  const bool found_overlay = meXZBoxGrabLayerIterator(data, kLayerOverlay, min_x, min_z, max_x, max_z, callback, context);
  if (found_overlay || found_base) {
    return;
  }
  int32_t closest;
  aStarDataPPGetClosestNodeToPosition(data, from, &closest);
  callback(data, closest, from, context);
}
DETIP_NATIVE(sub_821D55A0, _aStarDataPPXZBoxGrabIterator);

// meGetCylinderXZExtentsOnLayer(data, minX, minZ, numberOfNodesX, numberOfNodesZ, centre, radius, outMinX, outMaxX,
// outMinZ, outMaxZ): meGetNodeXZExtentsOnLayer for the square of the cylinder's radius around its centre (its four
// corners at the centre's height). Returns its result.
int32_t meGetCylinderXZExtentsOnLayer(const aStarData_s* data, float minX, float minZ, int32_t numberOfNodesX, int32_t numberOfNodesZ, const mlVec* centre, float radius, int32_t* outMinX, int32_t* outMaxX, int32_t* outMinZ, int32_t* outMaxZ) {
  const mlVec corners[4] = {
      {centre->x - radius, centre->y, centre->z - radius},
      {centre->x + radius, centre->y, centre->z - radius},
      {centre->x + radius, centre->y, centre->z + radius},
      {centre->x - radius, centre->y, centre->z + radius},
  };
  return meGetNodeXZExtentsOnLayer(data, minX, minZ, numberOfNodesX, numberOfNodesZ, corners, outMinX, outMaxX, outMinZ, outMaxZ);
}
DETIP_NATIVE(sub_821D5780, meGetCylinderXZExtentsOnLayer);

// meDonutGrabLayerIterator(data, centre, layer, minX, minZ, maxX, maxZ, testInner, innerSq, outerSq, testOuter,
// callback, context): callback(data, node, position, context) for every node of the layer's cells in the box whose XZ
// distance squared from the centre is inside the donut: not beyond outerSq when testOuter, not below innerSq when
// testInner. Whether any was. Layer bit 0 picks the base grid, bit 1 the overlay, neither node -1.
int32_t meDonutGrabLayerIterator(const aStarData_s* data, const mlVec* centre, uint32_t layer, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ, uint32_t testInner, float innerSq, float outerSq, uint32_t testOuter, aStarDataIteratorFunc callback, void* context) {
  const aStarDataPP_s* pp = PP(data);
  int32_t found = 0;
  mlVec position;
  for (int32_t z = minZ; z <= maxZ; ++z) {
    for (int32_t x = minX; x <= maxX; ++x) {
      uint32_t node = 0xFFFFFFFFu;
      if ((layer & 1) != 0) {
        node = static_cast<uint32_t>(pp->numberOfNodesBaseX) * static_cast<uint32_t>(z) + static_cast<uint32_t>(x);
      } else if ((layer & 2) != 0) {
        node = static_cast<uint32_t>(pp->numberOfNodesOverlayX) * static_cast<uint32_t>(z) + static_cast<uint32_t>(pp->numberOfNodesBase) + static_cast<uint32_t>(x);
      }
      const mlVec& at = Node(data, static_cast<int32_t>(node))->position;
      const float px = at.x;
      const float pz = at.z;
      position = at;
      if (testInner != 0 || testOuter != 0) {
        const float dx = px - centre->x;
        const float dz = pz - centre->z;
        const float distance_sq = dx * dx + dz * dz;
        if (testOuter != 0 && distance_sq > outerSq) {
          continue;
        }
        if (testInner != 0 && distance_sq < innerSq) {
          continue;
        }
      }
      found = 1;
      callback(data, static_cast<int32_t>(node), &position, context);
    }
  }
  return found;
}
DETIP_NATIVE(sub_821D5CF8, meDonutGrabLayerIterator);

// aStarDataPPDonutGrabIterator(data, centre, innerRadius, outerRadius, callback, context): the callback for every node
// of both layers inside the donut around the centre (the outer edge pushed out by a cell's diagonal, so a node whose
// cell reaches into it counts; either edge is only tested when its radius is above 0). The cells looked at are those of
// the square of outerRadius around the centre. When no node was inside, the callback gets the node closest to the
// centre, with the centre as its position.
void aStarDataPPDonutGrabIterator(const aStarData_s* data, const mlVec* centre, float innerRadius, float outerRadius, aStarDataIteratorFunc callback, void* context) {
  const aStarDataPP_s* pp = PP(data);
  const uint32_t test_inner = innerRadius > 0.0f ? 1 : 0;
  const uint32_t test_outer = outerRadius > 0.0f ? 1 : 0;
  const float reach = outerRadius + pp->nodeRadius * kSquareRootOfTwo;
  const float inner_sq = innerRadius * innerRadius;
  const float outer_sq = reach * reach;
  int32_t min_x;
  int32_t max_x;
  int32_t min_z;
  int32_t max_z;
  const auto layer = [&](uint32_t layer_bit, float origin_x, float origin_z, int32_t nodes_x, int32_t nodes_z) {
    meGetCylinderXZExtentsOnLayer(data, origin_x, origin_z, nodes_x, nodes_z, centre, outerRadius, &min_x, &max_x, &min_z, &max_z);
    return meDonutGrabLayerIterator(data, centre, layer_bit, min_x, min_z, max_x, max_z, test_inner, inner_sq, outer_sq, test_outer, callback, context);
  };
  const int32_t found_base = layer(kLayerBase, pp->minBaseX, pp->minBaseZ, pp->numberOfNodesBaseX, pp->numberOfNodesBaseZ);
  const int32_t found_overlay = layer(kLayerOverlay, pp->minOverlayX, pp->minOverlayZ, pp->numberOfNodesOverlayX, pp->numberOfNodesOverlayZ);
  if ((found_overlay | found_base) != 0) {
    return;
  }
  aStarDataPPGetClosestNodeToPosition(data, centre, &min_x);
  callback(data, min_x, centre, context);
}
DETIP_NATIVE(sub_821D53F8, aStarDataPPDonutGrabIterator);

// meGetNodeXZExtentsOnLayer(data, minX, minZ, numberOfNodesX, numberOfNodesZ, corners, outMinX, outMaxX, outMinZ,
// outMaxZ): the range of cells the four corner positions fall in, on the layer with that origin and size. Returns 1.
int32_t meGetNodeXZExtentsOnLayer(const aStarData_s* data, float minX, float minZ, int32_t numberOfNodesX, int32_t numberOfNodesZ, const mlVec* corners, int32_t* outMinX, int32_t* outMaxX, int32_t* outMinZ, int32_t* outMaxZ) {
  const float node_size = PP(data)->nodeSize;
  int32_t x[4];
  int32_t z[4];
  for (int i = 0; i < 4; ++i) {
    meGetClosestNodeToPositionOnLayer(&corners[i], node_size, minX, minZ, numberOfNodesX, numberOfNodesZ, &x[i], &z[i]);
  }
  int32_t low_x = x[0];
  int32_t high_x = x[0];
  if (x[0] < x[1]) {
    high_x = x[1];
  } else {
    low_x = x[1];
  }
  int32_t low_z = z[0];
  int32_t high_z = z[0];
  if (z[0] < z[1]) {
    high_z = z[1];
  } else {
    low_z = z[1];
  }
  for (int i = 2; i < 4; ++i) {
    low_x = std::min(x[i], low_x);
    high_x = std::max(high_x, x[i]);
    low_z = std::min(z[i], low_z);
    high_z = std::max(high_z, z[i]);
  }
  *outMinX = low_x;
  *outMaxX = high_x;
  *outMinZ = low_z;
  *outMaxZ = high_z;
  return 1;
}
DETIP_NATIVE(sub_821D5820, meGetNodeXZExtentsOnLayer);

// meIsDiagonalAcrossSolid(data, from, x, z, direction, layer, surfaceTable): true when one of the two cells a diagonal
// step from (x, z) passes between is solid: something solid on it, a solid surface, or, with transition costs, a surface
// change from `from`'s surface the table marks. Both ends of the step must be on the grid. The two cells are then on it
// too, each having the column of one end and the row of the other, so they need no bounds test.
bool meIsDiagonalAcrossSolid(const aStarData_s* data, const aStarNodeData_s* from, int32_t x, int32_t z, int32_t direction, uint32_t layer, const aStarSurfaceTable_s* surfaceTable) {
  const DiagonalCells& diagonal = kDiagonalCells[direction];
  const Offset cells[2] = {{diagonal.first.x + x, diagonal.first.z + z}, {diagonal.second.x + x, diagonal.second.z + z}};
  const aStarDataPP_s* pp = PP(data);
  for (const Offset& cell : cells) {
    const aStarNodeData_s* node = Node(data, IndexOnLayer(pp, layer, cell.x, cell.z));
    if (SolidCount(node) != 0) {
      return true;
    }
    if (surfaceTable == nullptr) {
      continue;
    }
    const uint8_t surface = SurfaceOf(node);
    if (surfaceTable->costs[surface] == 0.0f) {
      return true;
    }
    if (!aStarSurfaceTableIsTransitionCostEnabled(surfaceTable)) {
      continue;
    }
    const uint32_t from_surface = aStarDataGetSurfacePtr(from);
    if (TransitionBit(surfaceTable->transitionMask, from_surface * 27u + surface)) {
      return true;
    }
  }
  return false;
}
DETIP_NATIVE(sub_821D5980, meIsDiagonalAcrossSolid);

// meXZBoxGrabLayerIterator(data, layer, minX, minZ, maxX, maxZ, callback, context): callback(data, node, position,
// context) for every node of the layer in the inclusive cell range, row by row, with a copy of the node's position.
// True when the range held a cell.
bool meXZBoxGrabLayerIterator(const aStarData_s* data, uint32_t layer, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ, aStarDataIteratorFunc callback, void* context) {
  const aStarDataPP_s* pp = PP(data);
  mlVec position;
  bool found = false;
  for (int32_t z = minZ; z <= maxZ; ++z) {
    if (minX > maxX) {
      continue;
    }
    found = true;
    for (int32_t x = minX; x <= maxX; ++x) {
      const int32_t node = IndexOnLayer(pp, layer, x, z);
      const aStarNodeData_s* node_data = Node(data, node);
      position = node_data->position;
      callback(data, node, &position, context);
    }
  }
  return found;
}
DETIP_NATIVE(sub_821D5E50, meXZBoxGrabLayerIterator);

// meGetSuccessorXZ(data, x, z, layer, direction, successorX, successorZ, successorLayer): the cell a step goes to:
// directions 0 to 7 are the neighbours on the layer, 8 to 11 the cells of the other layer (from the base up when the
// layer has the base bit). True when the cell is on its grid.
bool meGetSuccessorXZ(const aStarData_s* data, int32_t x, int32_t z, uint32_t layer, int32_t direction, int32_t* successorX, int32_t* successorZ, uint32_t* successorLayer) {
  if (direction < kFirstLayerChangeDirection) {
    *successorLayer = layer;
    const Offset& offset = kSuccessorOffsets[direction];
    *successorZ = offset.z + z;
    *successorX = offset.x + x;
  } else if ((layer & kLayerBase) != 0) {
    *successorLayer = kLayerOverlay;
    const Offset& offset = kFromBaseOffsets[direction - kFirstLayerChangeDirection];
    *successorX = offset.x + x;
    *successorZ = offset.z + z;
  } else {
    *successorLayer = kLayerBase;
    const Offset& offset = kFromOverlayOffsets[direction - kFirstLayerChangeDirection];
    *successorZ = offset.z + z;
    *successorX = offset.x + x;
  }
  const aStarDataPP_s* pp = PP(data);
  const bool on_base = (*successorLayer & kLayerBase) != 0;
  const int32_t width = on_base ? pp->numberOfNodesBaseX : pp->numberOfNodesOverlayX;
  const int32_t height = on_base ? pp->numberOfNodesBaseZ : pp->numberOfNodesOverlayZ;
  if (*successorX < 0 || *successorX >= width) {
    return false;
  }
  return *successorZ >= 0 && *successorZ < height;
}
DETIP_NATIVE(sub_821D5B30, meGetSuccessorXZ);

// meGetClosestNodeToPositionOnLayer(position, nodeSize, minX, minZ, numberOfNodesX, numberOfNodesZ, x, z): the cell of
// a grid the position falls in, rounded with 0.49999999 subtracted so the edges round down, then clamped to the grid.
// True when no clamping was needed.
bool meGetClosestNodeToPositionOnLayer(const mlVec* position, float nodeSize, float minX, float minZ, int32_t numberOfNodesX, int32_t numberOfNodesZ, int32_t* x, int32_t* z) {
  const float scale = 1.0f / nodeSize;
  const auto cell = [&](float offset) {
    const double rounded = static_cast<double>(fpu::ConvertToInt64(static_cast<double>(offset * scale) - kJustUnderHalf));
    return fpu::ConvertToInt32TowardZero(static_cast<float>(rounded));
  };
  *x = cell(position->x - minX);
  *z = cell(position->z - minZ);
  bool inside = true;
  if (*x < 0) {
    *x = 0;
    inside = false;
  } else if (*x > numberOfNodesX - 1) {
    *x = numberOfNodesX - 1;
    inside = false;
  }
  if (*z < 0) {
    *z = 0;
    return false;
  }
  if (*z > numberOfNodesZ - 1) {
    *z = numberOfNodesZ - 1;
    return false;
  }
  return inside;
}
DETIP_NATIVE(sub_821D5C38, meGetClosestNodeToPositionOnLayer);

// aStarDataPP_meIsOtherLayerDiagonalSolid(data, fromX, fromZ, toX, toZ, layer, surfaceTable): true when the cell of the
// other layer a diagonal step from (fromX, fromZ) to (toX, toZ) passes over is solid (as aStarDataIsSolid). A step that
// is no diagonal takes direction 0; the successor's grid test is not looked at.
bool aStarDataPP_meIsOtherLayerDiagonalSolid(const aStarData_s* data, int32_t fromX, int32_t fromZ, int32_t toX, int32_t toZ, uint32_t layer, const aStarSurfaceTable_s* surfaceTable) {
  const int32_t dx = toX - fromX;
  const int32_t dz = toZ - fromZ;
  int32_t direction = 0;
  for (int32_t diagonal = 4; diagonal < 8; ++diagonal) {
    if (kSuccessorOffsets[diagonal].x == dx && kSuccessorOffsets[diagonal].z == dz) {
      direction = diagonal + 4;
      break;
    }
  }
  int32_t x;
  int32_t z;
  uint32_t successor_layer;
  meGetSuccessorXZ(data, fromX, fromZ, layer, direction, &x, &z, &successor_layer);
  const aStarDataPP_s* pp = PP(data);
  int32_t index = 0;
  if (successor_layer == kLayerBase) {
    index = pp->numberOfNodesBaseX * z + x;
  } else if (successor_layer == kLayerOverlay) {
    index = pp->numberOfNodesOverlayX * z + pp->numberOfNodesBase + x;
  }
  const aStarNodeData_s* node = Node(data, index);
  if (SolidCount(node) != 0) {
    return true;
  }
  if (surfaceTable == nullptr) {
    return false;
  }
  return surfaceTable->costs[SurfaceOf(node)] == 0.0f;
}
DETIP_NATIVE(sub_821D63C0, aStarDataPP_meIsOtherLayerDiagonalSolid);

// j_meLineGrabBothLayersIterator(data, from, to, callback, context): the jump to meLineGrabBothLayersIterator, the PP
// graph's line iterator.
uint32_t j_meLineGrabBothLayersIterator(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context) {
  return meLineGrabBothLayersIterator(data, from, to, callback, context);
}
DETIP_NATIVE(sub_821D5778, j_meLineGrabBothLayersIterator);

// aStarDataPPGetNodeSuccessor(in, cost, successor, direction): the next usable neighbour of in's node from *direction
// on (the eight directions of its layer, then the four layer changes), skipping the unconnected, occupied, solid, too
// small and diagonal across solid ones as in asks, or charging them 5 extra. Writes the successor's index, the
// direction after it, and (when asked) the step's cost: the distance times the surface cost, scaled by the partial
// occupancy and the node's cost scale, plus the extra costs and a surface transition cost. Null when none is left.
aStarNodeData_s* aStarDataPPGetNodeSuccessor(const aStarDataGetNodeSuccessorContextIn_s* in, float* cost, int32_t* successor, int32_t* direction) {
  const aStarData_s* data = in->data;
  int32_t next = *direction;
  int32_t x;
  int32_t z;
  uint32_t layer;
  aStarDataPPGetNodeXZ(data, in->node, &x, &z, &layer);
  uint32_t bit = ShiftLeftWord(1, static_cast<uint32_t>(next));
  const aStarNodeData_s* from = Node(data, in->node);
  const aStarSurfaceTable_s* table = in->surfaceTable;
  for (; next < kNumberOfDirections; bit <<= 1) {
    const int32_t step = next++;
    float solid_cost = 0.0f;
    float occupied_cost = 0.0f;
    bool too_small = false;
    if (in->checkConnectivity != 0 && step < kFirstLayerChangeDirection && (from->connectionMask & bit) == 0) {
      continue;
    }
    int32_t to_x;
    int32_t to_z;
    uint32_t to_layer;
    if (!meGetSuccessorXZ(data, x, z, layer, step, &to_x, &to_z, &to_layer)) {
      continue;
    }
    const int32_t index = IndexOnLayer(PP(data), to_layer, to_x, to_z);
    aStarNodeData_s* node = Node(data, index);
    const uint32_t flags = node->flags;
    if (OccupancyCount(node) != 0 && (flags & 1) == 0) {
      if (in->allowOccupied == 0) {
        continue;
      }
      occupied_cost = kExtraCost;
    }
    if (in->requiresFreeSpaceTest != 0 && std::bit_cast<uint32_t>(node->freeSpaceRadius) != 0 && in->freeSpaceRadius > node->freeSpaceRadius) {
      too_small = true;
    }
    const bool solid = SolidCount(node) != 0;
    if (in->allowSolid == 0) {
      if (solid || (table != nullptr && table->costs[SurfaceOf(node)] == 0.0f)) {
        continue;
      }
    } else if (in->extraCostSolid != 0) {
      if (solid || (table != nullptr && table->costs[SurfaceOf(node)] == 0.0f)) {
        solid_cost = kExtraCost;
      }
    }
    if (step > 3 && step < kFirstLayerChangeDirection) {
      if (aStarDataPP_meIsOtherLayerDiagonalSolid(data, x, z, to_x, to_z, layer, table)) {
        if (in->allowSolid == 0) {
          continue;
        }
        if (in->extraCostSolid != 0) {
          solid_cost = kExtraCost;
        }
      } else if (in->excludeDiagonalsAcrossSolid != 0 && (in->allowSolid == 0 || in->extraCostSolid != 0)) {
        if (meIsDiagonalAcrossSolid(data, from, x, z, step, layer, table)) {
          if (in->extraCostSolid == 0) {
            continue;
          }
          solid_cost = kExtraCost;
        }
      }
    }
    if (too_small) {
      if (in->allowSolid == 0) {
        continue;
      }
      if (in->extraCostSolid != 0) {
        solid_cost = kExtraCost;
      }
    }
    if (cost != nullptr) {
      const float scale = node->extraCostScale;
      float surface_cost = 1.0f;
      if (table != nullptr && (ShiftLeftWord(1, SurfaceOf(node)) & in->surfacesAffectedBy) != 0) {
        surface_cost = table->costs[SurfaceOf(node)];
      }
      const float partial = static_cast<float>(static_cast<int32_t>(GetBits(node->flags, kNodePartialOccupancyCountShift, 4) + 1));
      const float total = solid_cost + partial * surface_cost * scale + occupied_cost;
      float transition = 0.0f;
      if (in->isSurfaceTransitionCostEnabled != 0) {
        // Retail does not test the table for null here.
        const uint32_t pair = SurfaceOf(from) * 27u + SurfaceOf(node);
        const bool set = (table->transitionMask->base[pair >> 3] & ShiftLeftWord(1, pair & 7)) != 0;
        transition = static_cast<float>(set ? 1 : 0) * table->transitionCost;
      }
      const float distance = Distance(from->position, node->position);
      *cost = transition + distance * total;
    }
    *successor = index;
    *direction = next;
    return node;
  }
  *direction = next;
  return nullptr;
}
DETIP_NATIVE(sub_821D4078, aStarDataPPGetNodeSuccessor);

// aStarDataPPGetClosestNodeToPosition(data, position, node): the node whose cell holds the position on x and z. Inside
// the base grid (kept 1e-4 inside its corner, and below the negated corner, as retail tests it) that is the base cell,
// or the overlay cell when the position is inside the overlay grid too and nearer that cell's centre; true. Outside,
// the base cell clamped to the grid; false. The original works on x and z pairs in the vector unit; each lane is the
// same single precision operation done here one at a time.
bool aStarDataPPGetClosestNodeToPosition(const aStarData_s* data, const mlVec* position, int32_t* node) {
  const aStarDataPP_s* pp = PP(data);
  const float at_x = position->x;
  const float at_z = position->z;
  const float base_x = pp->minBaseX + kEdgeMargin;
  const float base_z = pp->minBaseZ + kEdgeMargin;
  const float overlay_x = pp->minOverlayX + kEdgeMargin;
  const float overlay_z = pp->minOverlayZ + kEdgeMargin;
  const float node_size = pp->nodeSize;
  const float node_radius = pp->nodeRadius;
  const bool in_base = at_x >= base_x && at_z >= base_z && -base_x > at_x && -base_z > at_z;
  const bool in_overlay = at_x >= overlay_x && at_z >= overlay_z && -overlay_x > at_x && -overlay_z > at_z;
  if (!in_base) {
    const float offset_x = at_x - base_x;
    const float offset_z = at_z - base_z;
    const float last_column = pp->numberOfNodesBaseXFloat - 1.0f;
    const float last_row = pp->numberOfNodesBaseZFloat - 1.0f;
    const float row = CellOf(offset_z, node_size);
    const float column = CellOf(offset_x, node_size);
    const float row_clamped = std::min(std::max(0.0f, row), last_row);
    const float column_clamped = std::min(std::max(0.0f, column), last_column);
    *node = fpu::ConvertToInt32TowardZero(column_clamped + row_clamped * pp->numberOfNodesBaseXFloat);
    return false;
  }
  if (!in_overlay) {
    const float column = CellOf(at_x - base_x, node_size);
    const float row = CellOf(at_z - base_z, node_size);
    *node = fpu::ConvertToInt32TowardZero(column + row * pp->numberOfNodesBaseXFloat);
    return true;
  }
  const float base_column = CellOf(at_x - base_x, node_size);
  const float base_row = CellOf(at_z - base_z, node_size);
  const float overlay_column = CellOf(at_x - overlay_x, node_size);
  const float overlay_row = CellOf(at_z - overlay_z, node_size);
  const float base_centre_x = base_x + base_column * node_size + node_radius;
  const float base_centre_z = base_z + base_row * node_size + node_radius;
  const float overlay_centre_x = overlay_x + overlay_column * node_size + node_radius;
  const float overlay_centre_z = overlay_z + overlay_row * node_size + node_radius;
  const float to_base = LengthSquaredXZ(at_x - base_centre_x, at_z - base_centre_z);
  const float to_overlay = LengthSquaredXZ(at_x - overlay_centre_x, at_z - overlay_centre_z);
  if (to_overlay >= to_base) {
    *node = fpu::ConvertToInt32TowardZero(base_column + pp->numberOfNodesBaseXFloat * base_row);
  } else {
    *node = fpu::ConvertToInt32TowardZero(overlay_column + pp->numberOfNodesOverlayXFloat * overlay_row + pp->numberOfNodesBaseFloat);
  }
  return true;
}
DETIP_NATIVE(sub_821D4F90, aStarDataPPGetClosestNodeToPosition);

// meLineGrabBothLayersIterator(data, from, to, callback, context): callback(data, node, position, context) for the
// cells a line from `from` to `to` crosses on one layer (the end's layer, or the start's when from is off that layer),
// stepped Bresenham style: the start node, then per step the node nearest the midpoint between the last cell and the
// next (when it is neither) and the next cell, ending with the end node. Nothing when either end is off the grid or
// both are in one cell. Returns what the last callback returned (or the grid test's result when none was called).
uint32_t meLineGrabBothLayersIterator(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context) {
  const aStarDataPP_s* pp = PP(data);
  const float node_size = pp->nodeSize;
  int32_t end;
  aStarDataPPGetClosestNodeToPosition(data, to, &end);
  uint32_t layer = end < pp->numberOfNodesBase ? kLayerBase : kLayerOverlay;
  int32_t start = 0;
  if (!aStarDataPPGetClosestNodeToPositionForceLayer(data, layer, from, &start)) {
    aStarDataPPGetClosestNodeToPosition(data, from, &start);
    layer = start < pp->numberOfNodesBase ? kLayerBase : kLayerOverlay;
    aStarDataPPGetClosestNodeToPositionForceLayer(data, layer, to, &end);
  }
  const bool on_base = layer == kLayerBase;
  const float min_x = on_base ? pp->minBaseX : pp->minOverlayX;
  const float min_z = on_base ? pp->minBaseZ : pp->minOverlayZ;
  const int32_t count_x = on_base ? pp->numberOfNodesBaseX : pp->numberOfNodesOverlayX;
  const int32_t count_z = on_base ? pp->numberOfNodesBaseZ : pp->numberOfNodesOverlayZ;
  int32_t x;
  int32_t z;
  int32_t end_x;
  int32_t end_z;
  uint32_t result = meGetClosestNodeToPositionOnLayer(from, node_size, min_x, min_z, count_x, count_z, &x, &z) ? 1 : 0;
  if (result != 0) {
    result = meGetClosestNodeToPositionOnLayer(to, node_size, min_x, min_z, count_x, count_z, &end_x, &end_z) ? 1 : 0;
  }
  if (result == 0) {
    return result;
  }
  if (x == end_x && z == end_z) {
    return result;
  }
  GrabNode(data, start, callback, context);
  const int32_t dx = static_cast<int32_t>(static_cast<uint32_t>(end_x) - static_cast<uint32_t>(x));
  const int32_t dz = static_cast<int32_t>(static_cast<uint32_t>(end_z) - static_cast<uint32_t>(z));
  const int32_t twice_x = static_cast<int32_t>(static_cast<uint32_t>(WrappingAbs(dx)) << 1);
  const int32_t twice_z = static_cast<int32_t>(static_cast<uint32_t>(WrappingAbs(dz)) << 1);
  const int32_t step_x = dx < 0 ? -1 : 1;
  const int32_t step_z = dz < 0 ? -1 : 1;
  const bool along_x = twice_x > twice_z;
  int32_t error = along_x ? twice_z - twice_x / 2 : twice_x - twice_z / 2;
  int32_t previous = start;
  for (;;) {
    if (along_x) {
      if (error >= 0) {
        z += step_z;
        error -= twice_x;
      }
      x += step_x;
      error += twice_z;
    } else {
      if (error >= 0) {
        x += step_x;
        error -= twice_z;
      }
      z += step_z;
      error += twice_x;
    }
    const int32_t node = IndexOnLayer(pp, layer, x, z);
    const mlVec& cell = Node(data, node)->position;
    const mlVec& last = Node(data, previous)->position;
    const mlVec cell_copy = cell;
    const mlVec last_copy = last;
    mlVec middle_position;
    ml::mlVecMidpoint(&middle_position, &last_copy, &cell_copy);
    int32_t middle;
    aStarDataPPGetClosestNodeToPosition(data, &middle_position, &middle);
    if (middle != node && middle != previous) {
      result = callback(data, middle, &middle_position, context);
    }
    if (along_x ? x == end_x : z == end_z) {
      break;
    }
    result = callback(data, node, &cell_copy, context);
    previous = node;
  }
  result = GrabNode(data, end, callback, context);
  return result;
}
DETIP_NATIVE(sub_821D5F40, meLineGrabBothLayersIterator);

namespace {

// The ten radius constraints' names, radiusConstraint1 first (kPPRadiusConstraints has their bits).
constexpr const char* kPPRadiusConstraintNames[10] = {
    "radiusConstraint1", "radiusConstraint2", "radiusConstraint3", "radiusConstraint4", "radiusConstraint5", "radiusConstraint6", "radiusConstraint7", "radiusConstraint8", "radiusConstraint9", "radiusConstraint10",
};

// Turns the byte order of every field of count PP nodes, between host order and the guest's (big endian) memory the
// nodes block of a save holds: the words, the shorts and the bytes of aStarNodeDataPP_s in place.
void TurnPPNodes(aStarNodeDataPP_s* nodes, int32_t count) {
  auto turn = [](auto& value) { value = std::byteswap(value); };
  auto turnFloat = [](float& value) { value = std::bit_cast<float>(std::byteswap(std::bit_cast<uint32_t>(value))); };
  for (int32_t i = 0; i < count; ++i) {
    aStarNodeDataPP_s& node = nodes[i];
    aStarNodeData_s& data = node.nodeData;
    turnFloat(data.position.x);
    turnFloat(data.position.y);
    turnFloat(data.position.z);
    turn(data.flags);
    turnFloat(data.radius);
    turnFloat(data.freeSpaceRadius);
    turnFloat(data.extraCostScale);
    turn(data.nodeId);
    turn(node.radiusConstraints1To6);
    turn(node.radiusConstraints7To10);
  }
}

}  // namespace

// aStarDataPP_Serialise(stream, data): the common header, the grid's fields, then the nodes as one block in a sub
// structure, neither result looked at. The block is the guest's memory of the nodes, big endian, so the nodes are
// turned around for a write and back after it, and after a read that found them. Returns 1.
int32_t aStarDataPP_Serialise(serialise::serialiseStream_s* stream, aStarDataPP_s* data) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarDataPP_s));
  RWStructure(stream, &data->data, "__data", kTypeIdData, 1, aStarData_Serialise);
  RWInt(stream, &data->numberOfNodesBaseX, "numberOfNodesBaseX");
  RWInt(stream, &data->numberOfNodesBaseZ, "numberOfNodesBaseZ");
  RWFloat(stream, &data->numberOfNodesBaseXFloat, "numberOfNodesBaseXFloat");
  RWFloat(stream, &data->numberOfNodesBaseZFloat, "numberOfNodesBaseZFloat");
  RWInt(stream, &data->numberOfNodesBase, "numberOfNodesBase");
  RWFloat(stream, &data->numberOfNodesBaseFloat, "numberOfNodesBaseFloat");
  RWInt(stream, &data->numberOfNodesOverlayX, "numberOfNodesOverlayX");
  RWInt(stream, &data->numberOfNodesOverlayZ, "numberOfNodesOverlayZ");
  RWFloat(stream, &data->numberOfNodesOverlayXFloat, "numberOfNodesOverlayXFloat");
  RWFloat(stream, &data->nodeSize, "nodeSize");
  RWFloat(stream, &data->nodeRadius, "nodeRadius");
  RWFloat(stream, &data->minBaseX, "minBaseX");
  RWFloat(stream, &data->minBaseZ, "minBaseZ");
  RWFloat(stream, &data->minOverlayX, "minOverlayX");
  RWFloat(stream, &data->minOverlayZ, "minOverlayZ");
  auto* const nodes = reinterpret_cast<aStarNodeDataPP_s*>(data->data.nodes.get());
  const int32_t count = data->data.numberOfNodes;
  const uint32_t bytes = static_cast<uint32_t>(count * static_cast<int32_t>(sizeof(aStarNodeDataPP_s)));
  serialiseStreamRW_BeginStructureX(stream, nodes, "nodeData", kNodeSubStructure, 1);
  serialiseStreamSetStructureSizeIfUnset(stream, bytes);
  const bool writing = stream->streamType == kStreamWrite;
  if (writing) {
    TurnPPNodes(nodes, count);
  }
  const int32_t found = serialiseStreamRW_BlockX(stream, nodes, "nodes", bytes);
  if (writing || (stream->streamType == kStreamRead && found != 0)) {
    TurnPPNodes(nodes, count);
  }
  serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_821D6510, aStarDataPP_Serialise);

// aStarNodeDataPP_Serialise(stream, node): the common node data, then the ten radius constraints. Returns 1.
int32_t aStarNodeDataPP_Serialise(serialise::serialiseStream_s* stream, aStarNodeDataPP_s* node) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarNodeDataPP_s));
  RWStructure(stream, &node->nodeData, "__nodeData", kTypeIdNodeData, 1, aStarNodeData_Serialise);
  for (uint32_t i = 0; i < 10; ++i) {
    const aStarRadiusConstraintBits_s& bits = kPPRadiusConstraints[i];
    uint32_t* const word = bits.word == 0 ? &node->radiusConstraints1To6 : &node->radiusConstraints7To10;
    SerialiseBits(stream, word, bits.shift, bits.width, kPPRadiusConstraintNames[i]);
  }
  return 1;
}
DETIP_NATIVE(sub_821D6AA0, aStarNodeDataPP_Serialise);

}  // namespace detip::native::astar

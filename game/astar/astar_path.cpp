// astar_path, native: paths, the lists of points a search produces (a ds::dsList_s of aStarPathUnit_s), and following
// them.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::astar {

namespace {

namespace fpu = ml::fpu;
using ds::dsList_s;

constexpr float kUnitRadius = 8.0f;                                              // 0x82152408: the radius every path unit gets
constexpr float kOneThird = std::bit_cast<float>(0x3EAAAAABu);                  // 0x821612D0
constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0: 0.49999999
constexpr int32_t kMaxPathFixups = 10;  // aStarInst_s.numberOfPathFixups: patches allowed before a new search

aStarPathUnit_s* UnitAt(uint8_t* block) {
  return reinterpret_cast<aStarPathUnit_s*>(block);
}

aStarPathUnit_s* Unit(const dsList_s* path, uint32_t index) {
  return UnitAt(path->base + static_cast<uint32_t>(path->blockSize) * index);
}

void CopyNodePosition(aStarPathUnit_s* unit, const aStarData_s* data, int32_t node) {
  const aStarNodeData_s* node_data = Node(data, node);
  unit->position = node_data->position;
}

// A double rounded to the nearest whole number the way the original does it: fctid, back to double, to float.
float RoundThroughInt64(double value) {
  return static_cast<float>(fpu::ConvertToInt64(value));
}

bool IsNodeSolid(const aStarNodeData_s* node, const aStarSurfaceTable_s* surfaceTable) {
  if (SolidCount(node) != 0) {
    return true;
  }
  if (surfaceTable == nullptr) {
    return false;
  }
  return surfaceTable->costs[SurfaceOf(node)] == 0.0f;
}

// A node's position copied and appended to the path as a unit (aStarPathAddNode).
void AddNodeCopy(Ptr<dsList_s>* pathPtr, const aStarData_s* data, int32_t node) {
  const aStarNodeData_s* node_data = Node(data, node);
  const mlVec position = node_data->position;
  aStarPathAddNode(pathPtr, node, &position, kUnitRadius);
}

}  // namespace

// aStarPathGenerate(inst, pathPtr, initialPosition, finalPosition): the search's result as a path from the current node
// back along the parents to the destination node (node states keep their parent plus one, 0 for none). The first point
// takes initialPosition's x and z, the last finalPosition's, the rest their node's position. The list is emptied or,
// without one, allocated for 4 units.
void aStarPathGenerate(const aStarInst_s* inst, Ptr<dsList_s>* pathPtr, const mlVec* initialPosition, const mlVec* finalPosition) {
  const aStarData_s* data = inst->data;
  if (*pathPtr) {
    dsList_s* path = *pathPtr;
    path->listSize = 0;
    path->top = path->base;
  } else {
    *pathPtr = ds::dsListAllocX(sizeof(aStarPathUnit_s), 4);
  }
  const aStarNodeInst_s* current = NodeInst(inst, inst->currentNode);
  const int32_t destination = inst->destinationNode;
  const aStarNodeInst_s* destination_inst = NodeInst(inst, destination);
  const int32_t parent = current->parent - 1;
  const aStarNodeInst_s* step = nullptr;
  if (parent != -1) {
    step = NodeInst(inst, parent);
  }
  aStarPathUnit_s* first = static_cast<aStarPathUnit_s*>(ds::dsListInsert(pathPtr));
  const float initial_x = initialPosition->x;
  const float initial_z = initialPosition->z;
  first->node = current->node;
  first->radius = kUnitRadius;
  CopyNodePosition(first, data, first->node);
  first->position.x = initial_x;
  first->position.z = initial_z;
  while (parent != -1 && step != destination_inst) {
    const aStarNodeInst_s* node_inst = step;
    const aStarNodeData_s* node_data = Node(data, node_inst->node);
    const aStarNodeInst_s* next = NodeInst(inst, node_inst->parent - 1);
    // dsListInsert, inlined.
    dsList_s* path = *pathPtr;
    if (path->top == path->max) {
      *pathPtr = ds::meRealloc(path, path->allocSize);
      path = *pathPtr;
    }
    aStarPathUnit_s* unit = UnitAt(path->top);
    ++path->listSize;
    path->top += path->blockSize;
    unit->radius = kUnitRadius;
    unit->node = node_inst->node;
    unit->position = node_data->position;
    step = next;
  }
  aStarPathUnit_s* last = static_cast<aStarPathUnit_s*>(ds::dsListInsert(pathPtr));
  last->radius = kUnitRadius;
  last->node = destination;
  CopyNodePosition(last, data, destination);
  last->position.x = finalPosition->x;
  last->position.z = finalPosition->z;
}
DETIP_NATIVE(sub_821D8B50, aStarPathGenerate);

// aStarPathAddNode(pathPtr, node, position, radius): a unit appended to the path. Retail ignores radius: every unit gets
// 8.
void aStarPathAddNode(Ptr<dsList_s>* pathPtr, int32_t node, const mlVec* position, float radius) {
  aStarPathUnit_s* unit = static_cast<aStarPathUnit_s*>(ds::dsListInsert(pathPtr));
  unit->node = node;
  unit->radius = kUnitRadius;
  unit->position = *position;
}
DETIP_NATIVE(sub_821D8D50, aStarPathAddNode);

// aStarPathIsStillClear(path, inst): true while every node of the path but the last is free of solid things and solid
// surfaces, steps to the next one, and is not occupied unless confined. The first node is not tested for occupancy.
// (IDA names it aStarPathUpdateStartAndEndPoints; the beta's aStarPathIsStillClear matches it.)
bool aStarPathIsStillClear(const dsList_s* path, const aStarInst_s* inst) {
  uint8_t* const base = path->base;
  uint8_t* const top = path->top;
  const aStarData_s* data = inst->data;
  if (base == nullptr || top == nullptr) {
    return false;
  }
  const int32_t first_node = UnitAt(base)->node;
  const aStarNodeData_s* first = Node(data, first_node);
  if (SolidCount(first) != 0) {
    return false;
  }
  const aStarSurfaceTable_s* surfaces = &inst->surfaces;
  if (IsNodeSolid(first, surfaces)) {
    return false;
  }
  if (!_aStarDataPPAreNodesConnected(data, first_node, UnitAt(base + sizeof(aStarPathUnit_s))->node)) {
    return false;
  }
  uint8_t* const end = top - sizeof(aStarPathUnit_s);
  const aStarPathUnit_s* previous = nullptr;
  for (uint8_t* unit = base + sizeof(aStarPathUnit_s); unit < end; unit += sizeof(aStarPathUnit_s)) {
    const int32_t node = UnitAt(unit)->node;
    const aStarNodeData_s* node_data = Node(data, node);
    if (SolidCount(node_data) != 0) {
      return false;
    }
    if (surfaces != nullptr && IsNodeSolid(node_data, surfaces)) {
      return false;
    }
    if (previous != nullptr && !_aStarDataPPAreNodesConnected(data, previous->node, node)) {
      return false;
    }
    const uint16_t flags = node_data->flags;
    if (GetBits(flags, kNodeConfinedShift, 1) == 0 && GetBits(flags, kNodeOccupancyCountShift, 5) != 0) {
      return false;
    }
    previous = UnitAt(unit);
  }
  return true;
}
DETIP_NATIVE(sub_821D8DB0, aStarPathIsStillClear);

// aStarPathGetLength(path): the sum of the distances between consecutive points.
float aStarPathGetLength(const dsList_s* path) {
  uint8_t* const base = path->base;
  uint8_t* const top = path->top;
  float length = 0.0f;
  for (uint8_t* unit = base + sizeof(aStarPathUnit_s); unit < top; unit += sizeof(aStarPathUnit_s)) {
    const mlVec& from = UnitAt(unit - sizeof(aStarPathUnit_s))->position;
    const mlVec& to = UnitAt(unit)->position;
    length += Distance(from, to);
  }
  return length;
}
DETIP_NATIVE(sub_821D8F10, aStarPathGetLength);

// aStarPathGetPosAtCycle(path, cycle, position): the point at cycle (0 to 1) of the way through the list, as a whole
// unit: the last one for a cycle of 1.
void aStarPathGetPosAtCycle(const dsList_s* path, float cycle, mlVec* position) {
  const uint32_t count = path->listSize;
  const float scaled = static_cast<float>(static_cast<int32_t>(count)) * cycle;
  int32_t index = fpu::ConvertToInt32TowardZero(scaled);
  if (index == static_cast<int32_t>(count)) {
    index = static_cast<int32_t>(count) - 1;
  }
  const aStarPathUnit_s* unit = Unit(path, static_cast<uint32_t>(index));
  *position = unit->position;
}
DETIP_NATIVE(sub_821D8F80, aStarPathGetPosAtCycle);

// aStarPathGetInterpolatedPosAtCycle(path, cycle, position): the point at cycle (0 to 1) along the path, between the
// two units around it, with every segment counted as the same length.
void aStarPathGetInterpolatedPosAtCycle(const dsList_s* path, float cycle, mlVec* position) {
  const int32_t last = static_cast<uint16_t>(path->listSize + 0xFFFFu);
  const float step = 1.0f / static_cast<float>(last);
  const float segments = 1.0f / step;
  const float scaled = segments * cycle;
  int32_t from = fpu::ConvertToInt32TowardZero(RoundThroughInt64(static_cast<double>(scaled) - kJustUnderHalf));
  int32_t to = fpu::ConvertToInt32TowardZero(RoundThroughInt64(static_cast<double>(scaled) + kJustUnderHalf));
  if (from < 0) {
    from = 0;
  } else if (from > last) {
    from = last;
  }
  if (to < 0) {
    to = 0;
  } else if (to > last) {
    to = last;
  }
  const double steps = static_cast<double>(cycle) / static_cast<double>(step);
  const aStarPathUnit_s* a = Unit(path, static_cast<uint32_t>(to));
  const aStarPathUnit_s* b = Unit(path, static_cast<uint32_t>(from));
  const float whole = RoundThroughInt64(steps - kJustUnderHalf);
  float t = static_cast<float>((steps - static_cast<double>(whole)) * static_cast<double>(step));
  t = std::max(0.0f, t);
  t = std::min(t, 1.0f);
  const float weight = t * segments;
  *position = Lerp(b->position, a->position, weight);
}
DETIP_NATIVE(sub_821D8FE8, aStarPathGetInterpolatedPosAtCycle);

// aStarPathTryPatchUp(inst, node, target, keepStart): mends the search's path for a new start node and target without
// a new search. Two nodes next to each other become a two unit path. Otherwise a new start node replaces the units
// before the last one it steps to (refused with keepStart set), and a new target the units after the first one that
// steps to it, the kept last unit moved onto its node's position. A patch that leaves a path counts toward the limit of
// 10. Returns 1 when the path was patched (or needed nothing), 0 when it could not be and a new search is needed.
int32_t aStarPathTryPatchUp(aStarInst_s* inst, int32_t node, int32_t target, uint32_t keepStart) {
  Ptr<dsList_s>* path_ptr = &inst->path;
  if (!inst->path || inst->numberOfPathFixups >= kMaxPathFixups) {
    return 0;
  }
  dsList_s* path = inst->path;
  const aStarData_s* data = inst->data;
  if (_aStarDataPPAreNodesConnected(data, node, target)) {
    path->listSize = 0;
    path->top = path->base;
    AddNodeCopy(path_ptr, data, node);
    AddNodeCopy(path_ptr, data, target);
    inst->currentNode = node;
    inst->destinationNode = target;
    inst->numberOfPathFixups = 0;
    return 1;
  }

  const int32_t destination = inst->destinationNode;
  bool patched = false;
  if (node == destination) {
    return 0;
  }
  if (inst->currentNode != node) {
    // From the last unit back, the first that steps to the new start node; the units before it go.
    uint8_t* const base = path->base;
    uint8_t* unit = path->top - path->blockSize;
    if (keepStart != 0) {
      return 0;
    }
    int32_t index = static_cast<int32_t>(path->listSize) - 1;
    if (unit < base) {
      return 0;
    }
    while (!_aStarDataPPAreNodesConnected(data, UnitAt(unit)->node, node)) {
      unit -= sizeof(aStarPathUnit_s);
      --index;
      if (unit < base) {
        return 0;
      }
    }
    if (index == -1) {
      return 0;
    }
    for (int32_t remove = index; remove > 0; --remove) {
      ds::dsListRemoveBlock(path, path->base);
    }
    const aStarNodeData_s* node_data = Node(data, node);
    patched = true;
    aStarPathUnit_s* first = static_cast<aStarPathUnit_s*>(ds::dsListInsertAt(path_ptr, 0));
    first->radius = kUnitRadius;
    first->node = node;
    first->position = node_data->position;
    path = *path_ptr;
    inst->currentNode = node;
  }

  if (destination == target) {
    if (!patched) {
      return 1;
    }
  } else {
    // From the first unit on, the first that steps to the new target; the units after it go.
    uint8_t* const top = path->top;
    int32_t index = 0;
    uint8_t* unit = path->base;
    const int32_t count = static_cast<int32_t>(path->listSize);
    if (unit >= top) {
      return 0;
    }
    while (!_aStarDataPPAreNodesConnected(data, UnitAt(unit)->node, target)) {
      unit += sizeof(aStarPathUnit_s);
      ++index;
      if (unit >= top) {
        return 0;
      }
    }
    if (index == -1) {
      return 0;
    }
    for (int32_t remove = count - index - 1; remove > 0; --remove) {
      ds::dsListRemoveBlock(path, path->base + static_cast<uint32_t>(path->blockSize) * static_cast<uint32_t>(index + 1));
    }
    const int32_t remaining = static_cast<int32_t>(path->listSize);
    if (remaining > 0) {
      aStarPathUnit_s* last = Unit(path, static_cast<uint32_t>(remaining - 1));
      const aStarNodeData_s* node_data = Node(data, last->node);
      last->position = node_data->position;
    }
    AddNodeCopy(path_ptr, data, target);
    inst->destinationNode = target;
    path = *path_ptr;
  }
  if (static_cast<int32_t>(path->listSize) >= 1) {
    ++inst->numberOfPathFixups;
  }
  return 1;
}
DETIP_NATIVE(sub_821D9138, aStarPathTryPatchUp);

// meGetDirection(path, direction, position, lookahead): the direction from the first point of the path. With no
// lookahead, towards the second point, and position (when given) is the first point. Otherwise towards the point
// `lookahead` along a Bezier curve through the first four points after the first (the last point repeated when there
// are fewer), and position, which must then be given, is that point.
void meGetDirection(const dsList_s* path, mlVec* direction, mlVec* position, float lookahead) {
  uint8_t* const base = path->base;
  const aStarPathUnit_s* first = UnitAt(base);
  if (lookahead == 0.0f) {
    const aStarPathUnit_s* second = UnitAt(base + path->blockSize);
    *direction = second->position - first->position;
    if (position == nullptr) {
      return;
    }
    *position = first->position;
    return;
  }
  mlVec points[4];
  const uint32_t count = path->listSize;
  uint8_t* const top = path->top;
  uint8_t* unit = count > 1 ? base + sizeof(aStarPathUnit_s) : base;
  int32_t filled = 0;
  while (unit < top) {
    ++filled;
    const aStarPathUnit_s* from = UnitAt(unit);
    points[filled - 1] = from->position;
    unit += sizeof(aStarPathUnit_s);
    if (filled >= 4) {
      break;
    }
  }
  if (filled < 4) {
    const aStarPathUnit_s* last = UnitAt(base + (count - 1) * path->blockSize);
    for (int32_t i = filled; i < 4; ++i) {
      points[i] = last->position;
    }
  }
  const float t = meGetDeltaFromLookaheadDistance(lookahead, points);
  const float t_squared = t * t;
  const float u = 1.0f - t;
  const float three_t = t * 3.0f;
  const float three_t_squared = t_squared * 3.0f;
  const float t_cubed = t_squared * t;
  const float u_squared = u * u;
  const float u_cubed = u_squared * u;
  const float weight1 = three_t * u_squared;
  const float weight2 = three_t_squared * u;
  const auto curve = [&](float mlVec::*axis) { return (points[1].*axis) * weight1 + (points[0].*axis) * u_cubed + (points[3].*axis) * t_cubed + (points[2].*axis) * weight2; };
  const float curve_x = curve(&mlVec::x);
  const float curve_y = curve(&mlVec::y);
  const float curve_z = curve(&mlVec::z);
  *direction = {curve_x - first->position.x, curve_y - first->position.y, curve_z - first->position.z};
  *position = {curve_x, curve_y, curve_z};
}
DETIP_NATIVE(sub_821D94A8, meGetDirection);

// meGetDeltaFromLookaheadDistance(lookahead, points): how far (0 to 1) along the three segments between the four points
// a distance of lookahead lies, each segment a third; past the end, 1.
float meGetDeltaFromLookaheadDistance(float lookahead, const mlVec* points) {
  float lengths[3];
  for (int i = 0; i < 3; ++i) {
    lengths[i] = Distance(points[i], points[i + 1]);
  }
  const float total = lengths[2] + lengths[1] + lengths[0];
  const float starts[4] = {0.0f, lengths[0], lengths[0] + lengths[1], lengths[0] + lengths[1] + lengths[2]};
  lookahead = std::min(lookahead, total);
  for (int32_t i = 0; i < 3; ++i) {
    if (lookahead < starts[i] || lookahead > starts[i + 1]) {
      continue;
    }
    const float fraction = lengths[i] == 0.0f ? 1.0f : (lookahead - starts[i]) / lengths[i];
    return static_cast<float>(i) * kOneThird + fraction * kOneThird;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_821D9730, meGetDeltaFromLookaheadDistance);

// aStarPathSerialise(stream, pathPtr): the path's units through the dsList serialise loop. Returns 1.
int32_t aStarPathSerialise(serialise::serialiseStream_s* stream, Ptr<ds::dsList_s>* pathPtr) {
  uint8_t* unit = ds::dsListSerialiseInitX(stream, pathPtr, static_cast<int32_t>(sizeof(aStarPathUnit_s)), "pathPtr", 1);
  while (unit != nullptr) {
    aStarPathUnit_Serialise(stream, reinterpret_cast<aStarPathUnit_s*>(unit));
    unit = ds::dsListSerialiseLoopX(stream, *pathPtr, unit);
  }
  return 1;
}
DETIP_NATIVE(sub_821D9860, aStarPathSerialise);

// aStarPathUnit_Serialise(stream, unit): the node, the position and the radius. Returns 1.
int32_t aStarPathUnit_Serialise(serialise::serialiseStream_s* stream, aStarPathUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarPathUnit_s));
  RWInt(stream, &unit->node, "node");
  RWStructure(stream, &unit->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &unit->radius, "radius");
  return 1;
}
DETIP_NATIVE(sub_821D98C8, aStarPathUnit_Serialise);

}  // namespace detip::native::astar

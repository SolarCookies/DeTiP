// astar_nodelist, native: lists of the nodes of one graph, and sorting them by distance to a point.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "game/astar/astar.h"
#include "game/astar/astar_pending.h"
#include "game/astar/astar_support.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::astar {

namespace {

constexpr int32_t kAllocSize = 500;                                  // the units a node list grows by
constexpr float kEqualDistance = std::bit_cast<float>(0x3456BF95u);  // 0x82161288: 2e-7

// What aStarNodeListQuickSortRelativeTo leaves for its qsort compare function, per thread (the guest keeps one per TLS
// slot in a table at 0x82C34CD0).
struct SortWorkspace {
  const aStarData_s* data;
  mlVec position;
  float radiusSquared;
};

thread_local SortWorkspace t_sortWorkspace = {};

uint16_t* Unit(uint8_t* block) {
  return reinterpret_cast<uint16_t*>(block);
}

uint32_t UnitNode(uint16_t unit) {
  return static_cast<uint32_t>(unit) >> kNodeListUnitNodeShift;
}

}  // namespace

// aStarNodeListAlloc(data): a new empty node list of the graph.
aStarNodeList_s* aStarNodeListAlloc(aStarData_s* data) {
  aStarNodeList_s* list = static_cast<aStarNodeList_s*>(gl::glMemAlloc(sizeof(aStarNodeList_s)));
  ds::dsList2ConstructX(&list->nodeList, 2, kAllocSize, 0);
  list->data = data;
  return list;
}
DETIP_NATIVE(sub_821D8540, aStarNodeListAlloc);

// aStarNodeListConcat(listPtr, other): other's units appended to *listPtr (dsList2Insert inlined; the count of other's
// units is read once).
void aStarNodeListConcat(const Ptr<aStarNodeList_s>* listPtr, const aStarNodeList_s* other) {
  ds::dsList2_s* list = &(*listPtr)->nodeList;
  const uint16_t count = other->nodeList.listSize;
  for (uint32_t i = 0; i < count; ++i) {
    const uint16_t unit = *Unit(other->nodeList.base + static_cast<uint32_t>(other->nodeList.blockSize) * i);
    if (list->top == list->max) {
      uint8_t* const base = list->base;
      const uint32_t used = static_cast<uint32_t>(list->top - base);
      const uint32_t size = static_cast<uint32_t>(list->allocSize) * list->blockSize + used;
      uint8_t* const moved = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
      list->base = moved;
      list->top = moved + used;
      list->max = moved + size;
    }
    uint8_t* const block = list->top;
    list->listSize = static_cast<uint16_t>(list->listSize + 1);
    list->top = block + list->blockSize;
    *Unit(block) = unit;
  }
}
DETIP_NATIVE(sub_821D8598, aStarNodeListConcat);

// aStarNodeListSortedRelativeTo(list, position, closerFirst): the units insertion sorted by their node's distance to
// the position, nearest first when closerFirst is 1, farthest first when it is 0 (a NaN distance counts as not nearer).
void aStarNodeListSortedRelativeTo(aStarNodeList_s* list, const mlVec* position, int32_t closerFirst) {
  uint8_t* const base = list->nodeList.base;
  uint8_t* const top = list->nodeList.top;
  for (uint8_t* sorted = base; sorted < top; sorted += 2) {
    for (uint8_t* unit = sorted; unit > base; unit -= 2) {
      const aStarData_s* data = list->data;
      const float distance = DistanceSq(Node(data, static_cast<int32_t>(UnitNode(*Unit(unit))))->position, *position);
      const float previous = DistanceSq(Node(data, static_cast<int32_t>(UnitNode(*Unit(unit - 2))))->position, *position);
      const int32_t nearer = distance < previous ? 1 : 0;
      if (closerFirst != nearer) {
        break;
      }
      uint8_t temporary[2];
      std::memcpy(temporary, unit, 2);
      std::memcpy(unit, unit - 2, 2);
      std::memcpy(unit - 2, temporary, 2);
    }
  }
}
DETIP_NATIVE(sub_821D8670, aStarNodeListSortedRelativeTo);

// aStarNodeListQuickSortRelativeTo(list, position, radius): the units sorted (qsort with meIs1CloserToPointThan2) by
// how far their node's distance to the position is from radius.
void aStarNodeListQuickSortRelativeTo(aStarNodeList_s* list, const mlVec* position, float radius) {
  SortWorkspace* workspace = &t_sortWorkspace;
  workspace->position = *position;
  workspace->radiusSquared = radius * radius;
  workspace->data = list->data;
  uint8_t* const base = list->nodeList.base;
  if (list->nodeList.top > base) {
    crt::qsort(base, list->nodeList.listSize, list->nodeList.blockSize, meIs1CloserToPointThan2);
  }
}
DETIP_NATIVE(sub_821D8820, aStarNodeListQuickSortRelativeTo);

// meIs1CloserToPointThan2(unit1, unit2): the qsort compare of aStarNodeListQuickSortRelativeTo: -1 when unit1's node
// is nearer the workspace radius from its position than unit2's, 1 when it is farther, 0 when the two are within 2e-7
// of each other (or a NaN is involved).
int meIs1CloserToPointThan2(const void* unit1, const void* unit2) {
  const SortWorkspace* workspace = &t_sortWorkspace;
  const uint16_t node2 = *static_cast<const uint16_t*>(unit2);
  const uint16_t node1 = *static_cast<const uint16_t*>(unit1);
  const float radius_squared = workspace->radiusSquared;
  const aStarData_s* data = workspace->data;
  const float distance2 = DistanceSq(Node(data, static_cast<int32_t>(UnitNode(node2)))->position, workspace->position);
  const float distance1 = DistanceSq(Node(data, static_cast<int32_t>(UnitNode(node1)))->position, workspace->position);
  const float error2 = std::fabs(radius_squared - distance2);
  const float error1 = std::fabs(radius_squared - distance1);
  if (!(error1 < error2 - kEqualDistance) && !(error1 > error2 + kEqualDistance)) {
    return 0;
  }
  return error1 < error2 ? -1 : 1;
}
DETIP_NATIVE(sub_821D88D8, meIs1CloserToPointThan2);

// aStarNodeList_Serialise(stream, list): the units through the dsList2 serialise loop, then the graph pointer.
// Returns 1.
int32_t aStarNodeList_Serialise(serialise::serialiseStream_s* stream, aStarNodeList_s* list) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarNodeList_s));
  uint8_t* unit = ds::dsList2SerialiseInitX(stream, &list->nodeList, static_cast<int32_t>(sizeof(uint16_t)), "nodeList");
  while (unit != nullptr) {
    aStarNodeListUnit_Serialise(stream, reinterpret_cast<uint16_t*>(unit));
    unit = ds::dsList2SerialiseLoopX(stream, &list->nodeList, unit);
  }
  RWPointer(stream, &list->data, "data");
  return 1;
}
DETIP_NATIVE(sub_821D8A18, aStarNodeList_Serialise);

// aStarNodeListUnit_Serialise(stream, unit): the unit as one short. Returns 1.
int32_t aStarNodeListUnit_Serialise(serialise::serialiseStream_s* stream, uint16_t* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(uint16_t));
  RWShort(stream, unit, "toBeSerialised");
  return 1;
}
DETIP_NATIVE(sub_821D8AC0, aStarNodeListUnit_Serialise);

}  // namespace detip::native::astar

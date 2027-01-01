// support_astar_nodelist, native: A* node lists the support code builds: a copy sorted by distance from a point, and
// the entry nearest a point.

#include <cfloat>
#include <cstdint>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_core.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

// supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(out, list, point, maxDistance): *out set to a new node list
// (cleared) cloned from list, of the same graph, sorted by distance from point.
void supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(astar::aStarNodeList_s** out, const astar::aStarNodeList_s* list, const ml::mlVec* point, float maxDistance) {
  auto* copy = static_cast<astar::aStarNodeList_s*>(gl::glMemAllocCleared(sizeof(astar::aStarNodeList_s)));
  *out = copy;
  ds::dsList2Clone(&list->nodeList, &copy->nodeList, 1);
  copy->data = list->data;
  astar::aStarNodeListQuickSortRelativeTo(copy, point, maxDistance);
}
DETIP_NATIVE(sub_82287760, supportAStarNodeListAllocSortedRelativeToDistanceFromPoint);

// supportAStarNodeListGetClosestUnitToPoint(list, point): the list's entry (a half word each, the node index times 2)
// whose node is nearest point (squared distance below the largest float), or the list's first entry when none is.
// Retail quirk: the first entry itself is never measured; the search starts at the second.
const uint16_t* supportAStarNodeListGetClosestUnitToPoint(const astar::aStarNodeList_s* list, const ml::mlVec* point) {
  const auto* first = reinterpret_cast<const uint16_t*>(list->nodeList.base.get());
  const auto* end = reinterpret_cast<const uint16_t*>(list->nodeList.top.get());
  float best = FLT_MAX;  // 0x82161304
  const uint16_t* closest = first;
  const astar::aStarData_s* graph = list->data;
  const int32_t nodeSize = static_cast<int32_t>(graph->nodeStride);
  const uint8_t* nodes = graph->nodes;
  // The original walks four entries a turn while at least four are left, then one at a time.
  for (const uint16_t* entry = first + 1; entry < end; ++entry) {
    const auto* node = reinterpret_cast<const astar::aStarNodeData_s*>(nodes + static_cast<int32_t>(*entry >> astar::kNodeListUnitNodeShift) * nodeSize);
    const float distance = DistanceSq(*point, node->position);
    if (distance < best) {
      best = distance;
      closest = entry;
    }
  }
  return closest;
}
DETIP_NATIVE(sub_822877C8, supportAStarNodeListGetClosestUnitToPoint);

}  // namespace detip::native::support

// support_astar_path, native: where a path first runs into a blockage.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::support {

namespace {

constexpr int32_t kNoNode = -1;

}  // namespace

// supportAStarPathGetClosestNodeToBlockage(node, previous, path, table, height, astar): walking the path (a dsList_s
// whose blocks start with their node) from its end, node and previous set to the last step that is blocked, or to the
// node where a blocked stretch ends. Paths of two nodes or fewer have none. Returns 1 when one was found. (The
// original's sixth argument carries nothing.)
uint32_t supportAStarPathGetClosestNodeToBlockage(int32_t* node, int32_t* previous, const ds::dsList_s* path, const astar::aStarSurfaceTable_s* table, float height, const astar::aStarData_s* astar) {
  *node = kNoNode;
  *previous = kNoNode;
  const int32_t count = static_cast<int32_t>(path->listSize);
  if (count <= 2) {
    return 0;
  }
  int32_t last = kNoNode;
  bool inBlocked = false;
  for (int32_t index = count - 1; index != -1; --index) {
    const int32_t current = *reinterpret_cast<const int32_t*>(path->base.get() + static_cast<uint32_t>(path->blockSize) * static_cast<uint32_t>(index));
    if (last != kNoNode && supportPinataAStarIsNodeBlockedEx(astar, current, last, table, height, 0) != 0) {
      *node = current;
      *previous = last;
    }
    if (supportPinataAStarIsNodeBlockedEx(astar, current, kNoNode, table, height, 0) != 0) {
      inBlocked = true;
    } else if (inBlocked) {
      *node = current;
      inBlocked = false;
      *previous = last;
    }
    last = current;
  }
  return *node != kNoNode ? 1u : 0u;
}
DETIP_NATIVE(sub_822879C0, supportAStarPathGetClosestNodeToBlockage);

}  // namespace detip::native::support

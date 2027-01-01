// support_astar_fill, native: the serialised state of an A* seed fill: its workspace (the graph it fills, its two
// callbacks, the box it keeps to, its depth and free space radius) and the list of the nodes it has visited.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core.h"
#include "game/support/support_core_types.h"

namespace detip::native::support {

namespace {

// The serialise tree's type of a visited node.
constexpr uint32_t kNodeVisitedNode = 9055;

}  // namespace

// supportAStarFillVisitedNode_Serialise(stream, node): whether the node was visited. Returns 1.
int32_t supportAStarFillVisitedNode_Serialise(serialise::serialiseStream_s* stream, supportAStarFillVisitedNode_s* node) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportAStarFillVisitedNode_s));
  serialise::RWBool(stream, &node->isVisited, "isVisited");
  return 1;
}
DETIP_NATIVE(sub_822876C8, supportAStarFillVisitedNode_Serialise);

// supportAStarFillWorkspace_Serialise(stream, workspace): the workspace and each of its visited nodes. Returns 1. Both
// callbacks are saved under the name "variable", as the original does; they are the callers' functions, saved as
// their guest addresses (serialise_functionaddress.cpp).
int32_t supportAStarFillWorkspace_Serialise(serialise::serialiseStream_s* stream, supportAStarFillWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportAStarFillWorkspace_s));
  serialise::RWPointer(stream, &workspace->data, "data");
  serialise::RWFunction(stream, &workspace->isIncludedFn, "variable");
  serialise::RWFunction(stream, &workspace->actionFn, "variable");
  serialise::RWStructure(stream, &workspace->boxXZMin, "boxXZMin", ml::kTypeIdVec, 1, &ml::mlVec_Serialise);
  serialise::RWStructure(stream, &workspace->boxXZMax, "boxXZMax", ml::kTypeIdVec, 1, &ml::mlVec_Serialise);
  serialise::RWInt(stream, &workspace->maxDepth, "maxDepth");
  serialise::RWFloat(stream, &workspace->freeSpaceRadius, "freeSpaceRadius");
  serialise::RWBool(stream, &workspace->isUsingConsecutiveFills, "isUsingConsecutiveFills");
  for (uint8_t* block = ds::dsListSerialiseInitX(stream, &workspace->visitedNodes, sizeof(supportAStarFillVisitedNode_s), "visitedNodes", 0); block != nullptr; block = ds::dsListSerialiseLoopX(stream, workspace->visitedNodes, block)) {
    serialise::RWStructure(stream, reinterpret_cast<supportAStarFillVisitedNode_s*>(block), "visitedNodes", kNodeVisitedNode, 1, &supportAStarFillVisitedNode_Serialise);
  }
  return 1;
}
DETIP_NATIVE(sub_822873D0, supportAStarFillWorkspace_Serialise);

}  // namespace detip::native::support

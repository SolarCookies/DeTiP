// support_pinata_trapped, native: whether a pinata is trapped: a flood fill over the A* nodes around it, within a box
// sized by how many nodes it should be able to reach; trapped when the fill reaches fewer.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

namespace fpu = ml::fpu;

namespace {

constexpr float kSlack = -50.0f;    // 0x82161194: nodes the fill may fall short by
constexpr float kCellSize = 16.0f;  // 0x8200843C
constexpr uint32_t kExtraCells = 50;

// The queue holds twelve entries for every node the fill may count (144 bytes a node on the guest).
constexpr uint32_t kQueueEntriesPerNode = 12;

}  // namespace

// supportPinataTrappedCalculateIsTrapped(data, surfaces, count, centre, min, max, radius, list): whether the pinata at
// the centre is trapped: a fill from it (its reached nodes kept in the list) reaches fewer nodes than count scaled to
// the data's density. Returns 0 when it need not reach any. The surface table is what the fill tests solidity with
// (stage 1 calls it the pinata).
uint32_t supportPinataTrappedCalculateIsTrapped(const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t count, const ml::mlVec* centre, const ml::mlVec* min, const ml::mlVec* max, float radius, Ptr<astar::aStarNodeList_s>* nodeListPtr) {
  const auto* grid = reinterpret_cast<const astar::aStarDataPP_s*>(aStarData);
  const float nodes = static_cast<float>(count);
  const float across = static_cast<float>(aStarData->numberOfNodes);
  const float total = static_cast<float>(static_cast<uint32_t>(grid->numberOfNodesBase));
  const float density = across / total;
  const uint32_t wanted = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(nodes * density)));
  if (wanted == 0) {
    return 0;
  }
  supportPinataTrappedFill_s fill{};
  const float minZ = min->z;
  fill.maxDepth = 0xFFFFFFFFu;
  fill.min.y = 0.0f;
  fill.data = aStarData;
  const float maxZ = max->z;
  fill.clearQueued = 0;
  fill.radius = radius;
  const float slack = density * kSlack;
  const uint32_t limit = wanted - static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(slack)));
  const uint32_t queueSize = limit * kQueueEntriesPerNode * static_cast<uint32_t>(sizeof(supportPinataTrappedFillQueueEntry_s));
  fill.queueSize = queueSize;
  const float reach = static_cast<float>(count + kExtraCells) * kCellSize;
  const float minX = min->x;
  const float maxX = max->x;
  const float width = maxX - minX;
  const float extent = std::min(reach, width);
  const float centreX = centre->x;
  fill.max.x = centreX + extent;
  fill.max.y = 0.0f;
  const float centreZ = centre->z;
  fill.max.z = centreZ + extent;
  const float lowX = centreX - extent;
  fill.min.x = std::min(std::max(minX, lowX), maxX);
  const float lowZ = centreZ - extent;
  fill.min.z = std::min(std::max(minZ, lowZ), maxZ);
  auto* queue = static_cast<supportPinataTrappedFillQueueEntry_s*>(gl::glMemAlloc(queueSize));
  supportPinataTrappedFillParams_s params{};
  supportPinataTrappedFillResult_s result{};
  params.blockHeight = radius;
  params.data = aStarData;
  params.surfaces = surfaceTable;
  fill.queue = queue;
  fill.neighbourCount = 0;
  result.count = 0;
  result.limit = limit;
  astar::aStarNodeList_s* reached = *nodeListPtr;
  reached->nodeList.listSize = 0;
  result.data = aStarData;
  result.list = nodeListPtr;
  reached->nodeList.top = reached->nodeList.base;
  fill.read = queue;
  fill.write = queue;
  supportPinataTrappedFillSeedFill(&fill, centre, &params, &result);
  if (fill.queue != nullptr) {
    gl::glMemFree(fill.queue);
  }
  return result.count < wanted ? 1u : 0u;
}
DETIP_NATIVE(sub_825A6020, supportPinataTrappedCalculateIsTrapped);

}  // namespace detip::native::support

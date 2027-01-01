// imap_propagate, native: influence spread over the A* graph from each source: a flood fill that falls off with the
// depth of the fill.

#include <cstdint>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::imap {

namespace {

namespace fpu = ml::fpu;

constexpr float kBoundsInset = 0.1f;      // 0x8215C720
constexpr float kCellsPerSide = 0.0625f;  // 0x821611C8: a cell's side length in fill nodes
constexpr float kCutoffSign = 1.0f;       // 0x82161320, a double compared with the fsel's result
constexpr uint32_t kNoDepthLimit = 0xFFFFFFFFu;  // the fill's maxDepth: -1, every depth below it

// The fallen off value at depth.
template <typename Context>
float Falloff(const Context& context, uint32_t depth) {
  return context.falloffFn(context.value, WordToFloat(depth), context.falloffConstant);
}

const astar::aStarDataPP_s* PP(const astar::aStarData_s* data) {
  return reinterpret_cast<const astar::aStarDataPP_s*>(data);
}

// The flood fill's seed: the base layer node nearest wp (meGetClosestNodeToPositionOnLayer), its position.
mlVec SeedNodePosition(const astar::aStarData_s* aStarData, const mlVec* wp) {
  const astar::aStarDataPP_s* pp = PP(aStarData);
  const int32_t numberOfNodesX = pp->numberOfNodesBaseX;
  const mlVec seed = *wp;
  int32_t x;
  int32_t z;
  astar::meGetClosestNodeToPositionOnLayer(&seed, pp->nodeSize, pp->minBaseX, pp->minBaseZ, numberOfNodesX, pp->numberOfNodesBaseZ, &x, &z);
  const int32_t node = static_cast<int32_t>(static_cast<uint32_t>(numberOfNodesX) * static_cast<uint32_t>(z) + static_cast<uint32_t>(x));
  return astar::Node(aStarData, node)->position;
}

}  // namespace

// imapPropagateAStarFloodFillNoInhibit(data, scratchPtr, source, coord, cutoff): spreads a source's influence over the
// A* graph: the map's fill depths are cleared, then a flood fill from the base node nearest the source adds the fallen
// off value, over the cells a map cell holds ((sideLength / 16) squared, as an integer), into each cell it reaches.
// With a value of 0 or more the fill stops below cutoff over that count, with a negative one above minus it. The coord
// is not read.
void imapPropagateAStarFloodFillNoInhibit(imapData_s* data, void** scratchPtr, const imapCellItem_Source_s* source, const imapCoord_s* coord, float cutoff) {
  const imapCellFormatInst_s* cellFormat = data->cellFormat;
  const uint32_t influenceIndex = source->flags >> 1;
  const float value = source->value;
  astar::aStarData_s* const aStarData = data->onAStarData;
  const int32_t cellsPerSide = static_cast<int32_t>(fpu::ConvertToInt64TowardZero(cellFormat->sideLength * kCellsPerSide));
  const imapInfluenceCommon_s* influence = InfluenceAt(cellFormat, influenceIndex);
  imapPropagateIncludeContext_s include;
  include.falloffFn = influence->falloffFn;
  include.value = value;
  include.falloffConstant = influence->falloffConstant;
  const uint32_t cellsSquared = static_cast<uint32_t>(cellsPerSide) * static_cast<uint32_t>(cellsPerSide);
  const float divisor = static_cast<float>(cellsSquared);
  include.cutoff = cutoff / divisor;
  const bool positive = (value >= 0.0f ? 1.0f : -1.0f) == kCutoffSign;
  include.useCutoff = positive ? 1u : 0u;
  include.aStarData = aStarData;
  include.surfaces = nullptr;
  include.height = 0.0f;
  imapPropagateIncludeExtra_s includeExtra;
  includeExtra.divisor = divisor;
  includeExtra.data = data;
  includeExtra.influenceIndex = influenceIndex;
  imapPropagateActionContext_s action;
  action.falloffFn = influence->falloffFn;
  action.value = value;
  action.falloffConstant = influence->falloffConstant;
  action.aStarData = aStarData;
  action.divisor = divisor;
  action.data = data;
  action.influenceIndex = influenceIndex;
  // The fill depths cleared (glMemClear1, which the original inlines for one, two and four bytes).
  uint8_t* const depths = data->depthData.base;
  gl::glMemClear1(depths, 0, static_cast<uint32_t>(data->depthData.top - depths));
  const mlVec seed = SeedNodePosition(aStarData, &source->__item.wp);
  support::supportAStarFillPPSeedFill(&static_cast<imapPropagateFillScratch_s*>(*scratchPtr)->fill, &seed, &include, &action);
}
DETIP_NATIVE(sub_824F5988, imapPropagateAStarFloodFillNoInhibit);

// imapPropagateAStarFloodFillNoInhibitInit(data, scratchPtr): a new flood fill scratch for the map's A* data and the
// garden's bounds (pulled in by 0.1, its heights then cleared), into *scratchPtr.
void imapPropagateAStarFloodFillNoInhibitInit(const imapData_s* data, void** scratchPtr) {
  astar::aStarData_s* const aStarData = data->onAStarData;
  const float minX = data->gardenMinWp.x + kBoundsInset;
  const float minY = data->gardenMinWp.y;
  const float minZ = data->gardenMinWp.z + kBoundsInset;
  const float maxX = data->gardenMaxWp.x - kBoundsInset;
  const float maxY = data->gardenMaxWp.y;
  const float maxZ = data->gardenMaxWp.z - kBoundsInset;
  imapPropagateFillScratch_s* const scratch = static_cast<imapPropagateFillScratch_s*>(gl::glMemAlloc(sizeof(imapPropagateFillScratch_s)));
  support::supportAStarFillWorkspace_s& fill = scratch->fill;
  fill.data = aStarData;
  fill.isIncludedFn = imapPropagateAStarFillIsNodeIncludedCB;
  fill.actionFn = imapPropagateAStarFillActionCB;
  fill.boxXZMin = {minX, minY, minZ};
  fill.boxXZMax = {maxX, maxY, maxZ};
  fill.maxDepth = kNoDepthLimit;
  fill.boxXZMin.y = 0.0f;
  fill.isUsingConsecutiveFills = 0;
  fill.boxXZMax.y = 0.0f;
  fill.visitedNodes = nullptr;
  fill.freeSpaceRadius = 0.0f;
  *scratchPtr = scratch;
}
DETIP_NATIVE(sub_824F58A0, imapPropagateAStarFloodFillNoInhibitInit);

// imapPropagateAStarFloodFillNoInhibitRelease(scratchPtr): the scratch freed.
void imapPropagateAStarFloodFillNoInhibitRelease(void** scratchPtr) {
  gl::glMemFree(*scratchPtr);
  *scratchPtr = nullptr;
}
DETIP_NATIVE(sub_824F5B70, imapPropagateAStarFloodFillNoInhibitRelease);

// imapPropagateAStarFillIsNodeIncludedCB(node, from, depth, context): 1 when the fill goes on into node: a base layer
// node of the graph whose fallen off value is above 0 and passes the cutoff (at least it, a NaN failing; or with no
// cutoff not above minus it, a NaN passing), and that is not blocked coming from `from`.
int32_t imapPropagateAStarFillIsNodeIncludedCB(int32_t node, int32_t from, uint32_t depth, void* context) {
  const imapPropagateIncludeContext_s* include = static_cast<const imapPropagateIncludeContext_s*>(context);
  if (!(node < PP(include->aStarData)->numberOfNodesBase)) {
    return 0;
  }
  const float value = Falloff(*include, depth);
  if (!(value > 0.0f)) {
    return 0;
  }
  if (include->useCutoff != 0) {
    if (!(value >= include->cutoff)) {
      return 0;
    }
  } else if (value > include->cutoff * -1.0f) {
    return 0;
  }
  const int32_t blocked = support::supportPinataAStarIsNodeBlockedEx(include->aStarData, node, from, include->surfaces, include->height, 0);
  return blocked == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824F5BB0, imapPropagateAStarFillIsNodeIncludedCB);

// imapPropagateAStarFillActionCB(node, from, depth, context): the fallen off value, over the divisor, added to the
// influence in the cell under node. The depth is the fill depth of the map from `from` (0 for the first node).
int32_t imapPropagateAStarFillActionCB(int32_t node, int32_t from, uint32_t depth, void* context) {
  const imapPropagateActionContext_s* action = static_cast<const imapPropagateActionContext_s*>(context);
  const astar::aStarData_s* aStarData = action->aStarData;
  imapData_s* const data = action->data;
  const mlVec pos = astar::Node(aStarData, node)->position;
  const uint32_t fillDepth = from == -1 ? 0u : meCalcImapFillDepth(data, aStarData, from, &pos);
  const float value = Falloff(*action, fillDepth);
  const float delta = value / action->divisor;
  imapCoord_s coord;
  if (imapDataCellGetIMapCoordsFromWp(action->data, &pos, &coord) != 0) {
    const imapData_s* target = action->data;
    const uint32_t cell = target->depth * coord.z + coord.x;
    imapDataCellAddToInfluenceValue(target, action->influenceIndex, cell, delta);
  }
  return 1;
}
DETIP_NATIVE(sub_824F5C80, imapPropagateAStarFillActionCB);

// meCalcImapFillDepth(data, aStarData, from, wp): the fill depth of the cell under wp: the depth already in it, or for
// a cell not yet reached and other than the cell of node `from`, one more than that cell's (stored into it). The
// original reads the cells from its stack as the lookups left them, so a position outside the map gives whatever an
// earlier call left there; here such a cell is the first one, (0, 0).
uint32_t meCalcImapFillDepth(imapData_s* data, const astar::aStarData_s* aStarData, int32_t from, const mlVec* wp) {
  const mlVec fromPos = astar::Node(aStarData, from)->position;
  imapCoord_s cell = {0, 0};
  imapCoord_s fromCell = {0, 0};
  imapDataCellGetIMapCoordsFromWp(data, wp, &cell);
  imapDataCellGetIMapCoordsFromWp(data, &fromPos, &fromCell);
  const uint32_t width = data->depth;
  uint8_t* const depths = data->depthData.base;
  const uint32_t blockSize = data->depthData.blockSize;
  const uint32_t index = width * cell.z + cell.x;
  const uint32_t depth = depths[blockSize * index];
  if ((cell.x == fromCell.x && cell.z == fromCell.z) || depth != 0) {
    return depth;
  }
  const uint32_t fromIndex = width * fromCell.z + fromCell.x;
  const uint32_t next = static_cast<uint32_t>(depths[fromIndex * blockSize]) + 1;
  depths[blockSize * index] = static_cast<uint8_t>(next);
  return next;
}
DETIP_NATIVE(sub_824F5D68, meCalcImapFillDepth);

}  // namespace detip::native::imap

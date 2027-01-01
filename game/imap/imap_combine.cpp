// imap_combine, native: maps made from other maps: a weighted sum of influences, or a map of how fresh each cell is.

#include <algorithm>
#include <cstdint>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::imap {

namespace {

// fsel(value, value, 0): value, or 0 for a negative one.
float NotNegative(float value) {
  return std::max(0.0f, value);
}

}  // namespace

// imapCombineCreateMapFromMultiMapInfluenceWeightedSum(result, maps, numMaps, weights, numWeights): each cell of the
// result's first influence becomes the weighted average of the weighted influences of the maps in that cell.
void imapCombineCreateMapFromMultiMapInfluenceWeightedSum(const imapInst_s* result, const Ptr<imapInst_s>* maps, uint32_t numMaps, const imapCombineInfluenceWeight_s* weights, uint32_t numWeights) {
  const imapData_s* data = result->data;
  const uint32_t numCells = data->numCells;
  float totalWeight = 0.0f;
  for (uint32_t term = 0; term < numWeights; ++term) {
    totalWeight += weights[term].weight;
  }
  for (uint32_t cell = 0; cell < numCells; ++cell) {
    float sum = 0.0f;
    for (uint32_t term = 0; term < numWeights; ++term) {
      const imapCombineInfluenceWeight_s& weight = weights[term];
      const float factor = weight.weight;
      const imapData_s* source = maps[weight.sourceMapIndex]->data;
      const float value = imapDataCellGetInfluenceValue(source, weight.influenceIndex, cell);
      sum += value * factor;
    }
    if (ValueStorage(data, 0, cell) != nullptr) {
      imapDataCellSetInfluenceValue(data, 0, cell, sum / totalWeight);
    }
  }
}
DETIP_NATIVE(sub_824F1F50, imapCombineCreateMapFromMultiMapInfluenceWeightedSum);

// imapCombineCreateMapFromFreshness(source, staleFull, freshFull, threshold): a new map of the same cells whose first
// influence tells how fresh each cell of source is: from 0 up to 1 between threshold and freshFull for a freshness
// above the threshold, from 0 down to -1 between threshold and staleFull for one below (1 or -1 when the limit is the
// threshold itself).
imapInst_s* imapCombineCreateMapFromFreshness(const imapInst_s* source, float staleFull, float freshFull, float threshold) {
  const imapData_s* from = source->data;
  imapInst_s* const resultInst = meCreateResultsMap(source->scene, from, from->width, from->depth);
  const uint32_t numCells = from->numCells;
  const imapData_s* result = resultInst->data;
  for (uint32_t cell = 0; cell < numCells; ++cell) {
    const float freshness = ItemIndex(from, cell)->freshness;
    float value;
    if (!(threshold > freshness)) {
      const float clamped = std::max(threshold, freshness);
      if (freshFull == threshold) {
        value = 1.0f;
      } else {
        const float ratio = (std::min(clamped, freshFull) - threshold) / (freshFull - threshold);
        value = ratio > 1.0f ? 1.0f : NotNegative(ratio);
      }
    } else {
      const float clamped = std::max(staleFull, freshness);
      float ratio;
      if (staleFull == threshold) {
        ratio = 1.0f;
      } else {
        const float fraction = (std::min(clamped, threshold) - threshold) / (staleFull - threshold);
        ratio = fraction > 1.0f ? 1.0f : NotNegative(fraction);
      }
      value = ratio * -1.0f;
    }
    imapDataCellSetInfluenceValue(result, 0, cell, value);
  }
  return resultInst;
}
DETIP_NATIVE(sub_824F2138, imapCombineCreateMapFromFreshness);

// meCreateResultsMap(scene, sourceMapData, numCellsX, numCellsZ): a new map of the given cells around the source's
// centre, with a combine cell format of the source's side length that the map owns.
imapInst_s* meCreateResultsMap(app::appScene_s* scene, const imapData_s* sourceMapData, uint32_t numCellsX, uint32_t numCellsZ) {
  imapCellFormatParams_s params;
  imapCombineCellFormatParamsInit(&params);
  params.sideLength = sourceMapData->cellFormat->sideLength;
  params.useFloodFillDepths = 0;
  imapCellFormatInst_s* const cellFormat = NewInstance<imapCellFormatInst_s>(&params.__objParameters);
  const mlVec centre = sourceMapData->centreWp;
  imapInst_s* const inst = static_cast<imapInst_s*>(gl::glMemAlloc(sizeof(imapInst_s)));
  inst->scene = scene;
  inst->policy = nullptr;
  inst->data = imapDataCreate(scene, cellFormat, &centre, numCellsX & 0xFFFFu, numCellsZ & 0xFFFFu, 1, 0);
  inst->unknown_08 = -1;
  return inst;
}
DETIP_NATIVE(sub_824F22C0, meCreateResultsMap);

// imapCombineInfluenceWeight_Serialise(stream, weight): the map index, the influence and the weight.
int32_t imapCombineInfluenceWeight_Serialise(serialise::serialiseStream_s* stream, imapCombineInfluenceWeight_s* weight) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapCombineInfluenceWeight_s));
  RWInt(stream, &weight->sourceMapIndex, "sourceMapIndex");
  RWInt(stream, &weight->influenceIndex, "influenceIndex");
  RWFloat(stream, &weight->weight, "weight");
  return 1;
}
DETIP_NATIVE(sub_824F2370, imapCombineInfluenceWeight_Serialise);

}  // namespace detip::native::imap

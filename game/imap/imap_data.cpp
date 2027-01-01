// imap_data, native: an influence map's data: its cells, their items and influence values, and how it is saved.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::imap {

namespace {

constexpr float kNoValue = 0.0f;  // 0x8215C724
constexpr float kNoCost = 1.0f;   // the trapped test's surface costs start at 1 (0x3F800000)

// The block size of each item type's list (guest constant data at 0x820E650C: a source is 32 bytes, an inhibitor 28).
constexpr uint32_t kItemSizes[kItemTypes] = {sizeof(imapCellItem_Source_s), sizeof(imapCellItem_Inhibitor_s)};

using serialise::serialiseStream_s;

// The node types imapData_Serialise passes.
constexpr uint32_t kNodeDimensions = 19;        // serialiseTreeNodeType_SubStructure
constexpr int32_t kNodeCellItemIndex = -19510;  // imapCellItemIndex_s, passed sign extended

// The bytes of the dimensions sub structure: cellsX, cellsZ and numCells.
constexpr uint32_t kDimensionsSize = 3 * sizeof(uint32_t);

// Every block of a dsList2_s, serialised by body(block) (dsList2SerialiseInitX and dsList2SerialiseLoopX). blockSize is
// what a read rebuilds the list with.
template <typename Body>
void SerialiseList(serialiseStream_s* stream, ds::dsList2_s* list, int32_t blockSize, const char* name, Body body) {
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, list, blockSize, name); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, list, block)) {
    body(block);
  }
}

// Turns the influence values the first 4 bytes of a cell hold between host order and the guest's (each big endian, as
// the guest's cell held it). The cell layout repeats every totalSize bytes; a value not wholly inside the 4 bytes is
// left as it is. Without a cell format the 4 bytes are taken as one value. Turning twice gives the bytes back.
void TurnCellWord(const imapCellFormatInst_s* format, uint8_t* bytes) {
  if (format == nullptr || format->totalSize == 0 || format->influenceList == nullptr || format->influenceOffsets == nullptr) {
    std::reverse(bytes, bytes + 4);
    return;
  }
  const uint32_t count = format->influenceList->listSize;
  for (uint32_t cell = 0; cell < 4; cell += format->totalSize) {
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t at = cell + *Block<uint32_t>(format->influenceOffsets.get(), i);
      const uint32_t size = InfluenceAt(format, i)->size;
      if (at + size <= 4) {
        std::reverse(bytes + at, bytes + at + size);
      }
    }
  }
}

// An influence data block as the guest saves it: the first 4 bytes from the block's start read as one big endian int
// (the guest's list loop passes a 4 byte block size whatever the cell's size). Its bytes past the list's allocation
// are taken as zero; the guest reads whatever follows.
void SerialiseInfluenceWord(serialiseStream_s* stream, const imapCellFormatInst_s* format, uint8_t* block, const uint8_t* end) {
  const size_t available = std::min<size_t>(4, static_cast<size_t>(end - block));
  uint8_t bytes[4] = {};
  std::memcpy(bytes, block, available);
  TurnCellWord(format, bytes);
  uint32_t word = static_cast<uint32_t>(bytes[0]) << 24 | static_cast<uint32_t>(bytes[1]) << 16 | static_cast<uint32_t>(bytes[2]) << 8 | bytes[3];
  serialise::RWInt(stream, &word, "pItem");
  if (stream->streamType == serialise::kStreamRead) {
    for (int i = 0; i < 4; ++i) {
      bytes[i] = static_cast<uint8_t>(word >> (24 - 8 * i));
    }
    TurnCellWord(format, bytes);
    std::memcpy(block, bytes, available);
  }
}

}  // namespace

// imapDataCopyItems(source, target): target takes source's cell item index, its item lists (both the items and their
// free blocks), the new source list and the freshness range, and is marked as holding copied items.
void imapDataCopyItems(const imapData_s* source, imapData_s* target) {
  if (source == target) {
    return;
  }
  ds::dsList2Copy(&source->itemIndex, &target->itemIndex, 1);
  for (uint32_t type = 0; type < kItemTypes; ++type) {
    const ds::dsDynamicList_s* from = source->itemData[type];
    ds::dsDynamicList_s* to = target->itemData[type];
    ds::dsListCopy(from->dataList, &to->dataList);
    ds::dsListCopy(from->freeList, &to->freeList);
  }
  ds::dsList2Copy(&source->newSourceIndices, &target->newSourceIndices, 1);
  target->leastFresh = source->leastFresh;
  target->mostFresh = source->mostFresh;
  AtomicSwap(target->processingState, kDataItemsUpdating);
}
DETIP_NATIVE(sub_824F4720, imapDataCopyItems);

// imapDataClearInfluenceValues(data, value): every influence of every cell set to 0 through its storage type's setter.
// The value passed is not used.
void imapDataClearInfluenceValues(const imapData_s* data, float value) {
  const imapCellFormatInst_s* cellFormat = data->cellFormat;
  const uint32_t count = cellFormat->influenceList->listSize;
  if (data->numCells == 0) {
    return;
  }
  for (uint32_t cell = 0; cell < data->numCells; ++cell) {
    for (uint32_t index = 0; index < count; ++index) {
      uint8_t* const storage = ValueStorage(data, index, cell);
      if (storage == nullptr) {
        continue;
      }
      const imapInfluenceCommon_s* influence = InfluenceAt(data->cellFormat, index);
      StorageOf(influence).set(storage, influence, kNoValue);
    }
  }
}
DETIP_NATIVE(sub_824F47D0, imapDataClearInfluenceValues);

// imapDataCreate(scene, cellFormat, centre, width, depth, ownsCellFormat, withItems): a new map of width by depth cells
// of the cell format, centred on centre: its bounds, every cell's item index empty and as fresh as the scene's time, the
// item lists when asked for, and the influence values and (for a format with flood fill depths) the depths of every
// cell. The trapped test starts with every surface cost at 1.
imapData_s* imapDataCreate(app::appScene_s* scene, imapCellFormatInst_s* cellFormat, const mlVec* centre, uint32_t width, uint32_t depth, uint32_t ownsCellFormat, uint32_t withItems) {
  const int32_t numCells = static_cast<int32_t>(width * depth);
  imapData_s* const data = static_cast<imapData_s*>(gl::glMemAlloc(sizeof(imapData_s)));
  data->onAStarData = nullptr;
  for (float& cost : data->trappedSurfaceTable.costs) {
    cost = kNoCost;
  }
  data->trappedSurfaceTable.transitionMask = nullptr;
  data->trappedSurfaceTable.transitionCost = kNoValue;
  data->trappedNodeList = nullptr;
  data->centreWp = *centre;
  data->isTrapped = 0;
  data->trappedEnabled = 0;
  data->cellFormat = cellFormat;
  data->width = width;
  data->depth = depth;
  data->ownsCellFormat = ownsCellFormat;
  data->numCells = static_cast<uint32_t>(numCells);
  AtomicSwap(data->processingState, kDataIdle);

  // The bounds: half the map's size each way along x and z, at the centre's height.
  const float side = data->cellFormat->sideLength;
  const float halfDepth = (static_cast<float>(depth) * side) * 0.5f;
  const float halfWidth = (static_cast<float>(width) * side) * 0.5f;
  data->minWp = {data->centreWp.x - halfWidth, data->centreWp.y, data->centreWp.z - halfDepth};
  const float maxX = data->centreWp.x + halfWidth;
  const float maxZ = data->centreWp.z + halfDepth;
  data->maxWp = {maxX, data->centreWp.y, maxZ};
  data->leastFresh = app::appSceneGetLightSecs(scene);
  data->mostFresh = app::appSceneGetLightSecs(scene);

  ds::dsList2ConstructX(&data->itemIndex, sizeof(imapCellItemIndex_s), numCells, 1);
  for (int32_t cell = 0; cell < numCells; ++cell) {
    imapCellItemIndex_s* const index = ItemIndex(data, static_cast<uint32_t>(cell));
    index->index[kItemSource] = -1;
    index->index[kItemInhibitor] = -1;
    index->freshness = app::appSceneGetLightSecs(scene);
  }

  int32_t newSourcesGrowth = 0;
  if (withItems != 0) {
    for (uint32_t type = 0; type < kItemTypes; ++type) {
      ds::dsDynamicList_s* const items = static_cast<ds::dsDynamicList_s*>(gl::glMemAlloc(sizeof(ds::dsDynamicList_s)));
      items->dataList = ds::dsListAllocX(static_cast<int32_t>(kItemSizes[type] & 0xFFFFu), 128);
      items->freeList = ds::dsListAllocX(sizeof(uint32_t), 16);
      data->itemData[type] = items;
    }
    newSourcesGrowth = 16;
  } else {
    data->itemData[kItemSource] = nullptr;
    data->itemData[kItemInhibitor] = nullptr;
  }
  ds::dsList2ConstructX(&data->newSourceIndices, sizeof(uint32_t), newSourcesGrowth, 0);
  ds::dsList2ConstructX(&data->influenceData, static_cast<int32_t>(data->cellFormat->totalSize), numCells, 1);
  const int32_t depths = data->cellFormat->useFloodFillDepths != 0 ? numCells : 0;
  ds::dsList2ConstructX(&data->depthData, 1, depths, 1);
  return data;
}
DETIP_NATIVE(sub_824F42B0, imapDataCreate);

// imapDataDestroy(data): the map and everything it owns freed: the trapped test's transition mask and node list, the
// item index and item lists, the new source, influence and depth lists, and the cell format when the map owns it (its
// delete inlined: its destructors, its block, and one off the factory's count of instances).
void imapDataDestroy(imapData_s* data) {
  if (data->trappedSurfaceTable.transitionMask) {
    gl::glMemFree(data->trappedSurfaceTable.transitionMask);
    data->trappedSurfaceTable.transitionMask = nullptr;
  }
  if (astar::aStarNodeList_s* const nodeList = data->trappedNodeList) {
    ds::dsList2Destruct(&nodeList->nodeList);
    gl::glMemFree(nodeList);
    data->trappedNodeList = nullptr;
  }
  ds::dsList2Destruct(&data->itemIndex);
  for (uint32_t type = 0; type < kItemTypes; ++type) {
    ds::dsDynamicList_s* const items = data->itemData[type];
    if (items == nullptr) {
      continue;
    }
    gl::glMemFree(items->dataList);
    gl::glMemFree(items->freeList);
    gl::glMemFree(items);
    data->itemData[type] = nullptr;
  }
  ds::dsList2Destruct(&data->newSourceIndices);
  ds::dsList2Destruct(&data->influenceData);
  ds::dsList2Destruct(&data->depthData);
  if (data->ownsCellFormat != 0) {
    imapCellFormatInst_s* const cellFormat = data->cellFormat;
    obj::objFactory_meCallDestructor(&cellFormat->__objInst, cellFormat->__objInst.defId, nullptr);
    gl::glMemFree(cellFormat);
    data->cellFormat = nullptr;
    obj::objFactoryInstanceCount() -= 1;
  }
  gl::glMemFree(data);
}
DETIP_NATIVE(sub_824F4540, imapDataDestroy);

// imapData_Serialise(stream, data): the map: its centre and bounds, its dimensions, the cell format (a pointer) and
// whether it owns it, the item lists (pointers), the cell item index, the new source indices, the influence values and
// depths of every cell, the freshness range, the processing state, the A* data (a pointer) and the garden's bounds.
// The dimensions are a sub structure whose end is not checked. Always 1.
int32_t imapData_Serialise(serialiseStream_s* stream, imapData_s* data) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapData_s));
  RWStructure(stream, &data->centreWp, "centreWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &data->minWp, "minWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &data->maxWp, "maxWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  if (serialiseStreamRW_BeginStructureX(stream, &data->width, "dimensions", kNodeDimensions, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, kDimensionsSize);
    RWInt(stream, &data->width, "cellsX");
    RWInt(stream, &data->depth, "cellsZ");
    RWInt(stream, &data->numCells, "numCells");
    serialiseStreamRW_EndStructureX2(stream);
  } else {
    serialiseStreamRW_Failed(stream, &data->width, kDimensionsSize);
  }
  RWPointer(stream, &data->cellFormat, "cellFormat");
  RWBool(stream, &data->ownsCellFormat, "ownsCellFormat");
  stream->isSerialisingLoop = 1;
  for (Ptr<ds::dsDynamicList_s>& items : data->itemData) {
    RWPointer(stream, &items, "itemData");
  }
  stream->isSerialisingLoop = 0;
  SerialiseList(stream, &data->itemIndex, static_cast<int32_t>(sizeof(imapCellItemIndex_s)), "itemIndex", [&](uint8_t* block) { RWStructure(stream, reinterpret_cast<imapCellItemIndex_s*>(block), "itemIndex", static_cast<uint32_t>(kNodeCellItemIndex), 1, imapCellItemIndex_Serialise); });
  SerialiseList(stream, &data->newSourceIndices, static_cast<int32_t>(sizeof(uint32_t)), "newSourceIndices", [&](uint8_t* block) { RWInt(stream, reinterpret_cast<uint32_t*>(block), "pItem"); });
  SerialiseList(stream, &data->influenceData, static_cast<int32_t>(sizeof(uint32_t)), "influenceData", [&](uint8_t* block) { SerialiseInfluenceWord(stream, data->cellFormat, block, data->influenceData.max); });
  SerialiseList(stream, &data->depthData, 1, "depthData", [&](uint8_t* block) { RWByte(stream, block, "pItem"); });
  RWFloat(stream, &data->leastFresh, "leastFresh");
  RWFloat(stream, &data->mostFresh, "mostFresh");
  RWInt(stream, &data->processingState, "processingState");
  RWPointer(stream, &data->onAStarData, "onAStarData");
  RWStructure(stream, &data->gardenMinWp, "gardenMinWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &data->gardenMaxWp, "gardenMaxWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824F48B0, imapData_Serialise);

}  // namespace detip::native::imap

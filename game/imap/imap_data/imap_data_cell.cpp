// imap_data_cell, native: one cell of an influence map: its influence values, its items, and where it lies in the
// world.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "game/ds/ds_dynamiclist.h"
#include "game/ds/ds_list2.h"
#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::imap {

namespace {

namespace fpu = ml::fpu;

constexpr float kNoValue = 0.0f;    // 0x8215C724
constexpr float kMinValue = -1.0f;  // 0x820F5ABC
constexpr float kMaxValue = 1.0f;   // 0x8215C734

// fctiwz of a value that is not negative, then one less when the int it gives is above the value (only a value that
// does not fit an int does that), kept to 16 bits.
uint32_t CellOf(float value) {
  int32_t cell = fpu::ConvertToInt32TowardZero(value);
  if (static_cast<float>(cell) > value) {
    cell -= 1;
  }
  return static_cast<uint32_t>(cell) & 0xFFFFu;
}

}  // namespace

// imapDataCellSetInfluenceValue(data, influenceIndex, cellIndex, value): the influence's value in the cell set through
// its storage type's setter.
void imapDataCellSetInfluenceValue(const imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex, float value) {
  uint8_t* const storage = ValueStorage(data, influenceIndex, cellIndex);
  if (storage == nullptr) {
    return;
  }
  const imapInfluenceCommon_s* influence = InfluenceAt(data->cellFormat, influenceIndex);
  StorageOf(influence).set(storage, influence, value);
}
DETIP_NATIVE(sub_824F3D58, imapDataCellSetInfluenceValue);

// imapDataCellAddToInfluenceValue(data, influenceIndex, cellIndex, delta): the value moved by delta, kept within -1
// and 1.
void imapDataCellAddToInfluenceValue(const imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex, float delta) {
  const float value = imapDataCellGetInfluenceValue(data, influenceIndex, cellIndex);
  const float clamped = std::min(std::max(kMinValue, value + delta), kMaxValue);
  imapDataCellSetInfluenceValue(data, influenceIndex, cellIndex, clamped);
}
DETIP_NATIVE(sub_824F3DC8, imapDataCellAddToInfluenceValue);

// imapDataCellAddInfluenceSource(data, influenceIndex, cellIndex, value, wp, representedInstance): a new source of the
// influence at wp, linked into the cell and listed as new. A list of 0 byte blocks traps, as the original's division
// by zero does.
void imapDataCellAddInfluenceSource(imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex, float value, const mlVec* wp, void* representedInstance) {
  imapCellItem_Source_s* const source = AsSource(imapDataCellItemCreate(data, kItemSource, wp));
  source->value = value;
  source->instanceId = representedInstance;
  source->flags = static_cast<uint8_t>(((influenceIndex << 1) & kSourceInfluenceIndexMask) | kSourceIsNew);
  imapCellItemIndexAddItem(data, ItemIndex(data, cellIndex), &source->__item);
  const uint32_t index = static_cast<uint32_t>(BlockIndex(ItemList(data, source->__item.type), source));
  ds::dsList2InsertAndSetBlock(&data->newSourceIndices, &index);
}
DETIP_NATIVE(sub_824F3E30, imapDataCellAddInfluenceSource);

// meRemoveItemLinks(data, item, cellIndex): item taken out of its cell's chain of items of its type.
void meRemoveItemLinks(imapData_s* data, const imapCellItem_s* item, uint32_t cellIndex) {
  const int32_t prev = item->prevItem;
  if (prev == -1) {
    ItemIndex(data, cellIndex)->index[item->type] = item->nextItem;
  } else {
    CellItem(data, item->type, prev)->nextItem = item->nextItem;
  }
  const int32_t next = item->nextItem;
  if (next < 0) {
    return;
  }
  CellItem(data, item->type, next)->prevItem = item->prevItem;
}
DETIP_NATIVE(sub_824F3EF0, meRemoveItemLinks);

// imapDataCellItemCreate(data, type, wp): a new unlinked item of type at wp.
imapCellItem_s* imapDataCellItemCreate(imapData_s* data, uint32_t type, const mlVec* wp) {
  imapCellItem_s* const item = static_cast<imapCellItem_s*>(ds::dsDynamicListInsert(data->itemData[type]));
  item->type = type;
  item->wp = *wp;
  item->prevItem = -1;
  item->nextItem = -1;
  return item;
}
DETIP_NATIVE(sub_824F3F90, imapDataCellItemCreate);

// imapDataCellGetInfluenceValue(data, influenceIndex, cellIndex): the influence's value in the cell from its storage
// type's getter, 0 when the cell has no storage for it.
float imapDataCellGetInfluenceValue(const imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex) {
  const uint8_t* const storage = ValueStorage(data, influenceIndex, cellIndex);
  if (storage == nullptr) {
    return kNoValue;
  }
  const imapInfluenceCommon_s* influence = InfluenceAt(data->cellFormat, influenceIndex);
  return StorageOf(influence).get(storage, influence);
}
DETIP_NATIVE(sub_824F40B0, imapDataCellGetInfluenceValue);

// imapDataCellGetIMapCoordsFromWp(data, wp, coord): nonzero when wp lies within the map on x and z (a NaN passes),
// with its cell in coord when coord is given.
int32_t imapDataCellGetIMapCoordsFromWp(const imapData_s* data, const mlVec* wp, imapCoord_s* coord) {
  if (wp->x < data->minWp.x) {
    return 0;
  }
  if (wp->z < data->minWp.z) {
    return 0;
  }
  if (wp->x > data->maxWp.x) {
    return 0;
  }
  if (wp->z > data->maxWp.z) {
    return 0;
  }
  if (coord == nullptr) {
    return 1;
  }
  const float offsetX = data->minWp.x - wp->x;
  const float offsetZ = data->minWp.z - wp->z;
  const float perCell = kMaxValue / data->cellFormat->sideLength;
  coord->x = CellOf(std::fabs(perCell * offsetX));
  coord->z = CellOf(std::fabs(perCell * offsetZ));
  return 1;
}
DETIP_NATIVE(sub_824F4128, imapDataCellGetIMapCoordsFromWp);

// imapDataCellGetMinMaxWp(data, min, max, coord): the corners of the cell at coord, at the map's lowest height, into
// min and max where given.
void imapDataCellGetMinMaxWp(const imapData_s* data, mlVec* min, mlVec* max, const imapCoord_s* coord) {
  const float minY = data->minWp.y;
  const float side = data->cellFormat->sideLength;
  const float halfSide = side * 0.5f;
  const float halfExtent = side * 0.5f;
  const float centreX = data->minWp.x + halfSide + static_cast<float>(coord->x) * side;
  const float centreZ = data->minWp.z + halfSide + static_cast<float>(coord->z) * side;
  if (min != nullptr) {
    *min = {centreX - halfExtent, minY, centreZ - halfExtent};
  }
  if (max != nullptr) {
    *max = {centreX + halfExtent, minY, centreZ + halfExtent};
  }
}
DETIP_NATIVE(sub_824F4218, imapDataCellGetMinMaxWp);

}  // namespace detip::native::imap

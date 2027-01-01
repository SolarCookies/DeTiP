#pragma once

// table, native: what the table code shares: reading row bytes, copying an asset's labels, closing assets, and the
// patterns the compiler inlined into the table functions (dsList2Insert and dsListInsert with their growth,
// dsList2Destruct, assetIdArrayFree, the binary search over a sorted entry list, the memcpy of a row). The inlined list
// code is kept as it was inlined rather than replaced by the native ds calls, so its growth matches the original's.

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/table/table.h"
#include "game/table/table_pending.h"
#include "game/table/table_types.h"
#include "game/tags/tags.h"

namespace detip::native::table {

// The tag a table falls back to when it has no entry for a pinata: its default row.
inline constexpr int32_t kDefaultTag = 1;

// The class of the animals, whose mod species get rows after the game's own: each a copy of its own row in the asset, or
// of the row of the species it is modelled on (tags::FindOwnOrBase). Their tags are above every tag of the game, so the
// rows stay sorted.
inline constexpr int32_t kClassAnimal = 0;

// A value of a row at any alignment, in host order.
template <typename T>
T Read(const uint8_t* at) {
  T value;
  std::memcpy(&value, at, sizeof(T));
  return value;
}

template <typename T>
void Write(uint8_t* at, T value) {
  std::memcpy(at, &value, sizeof(T));
}

// A table's animation labels (count of kAnimLabelSize bytes, NUL filled) from its asset's labels, in order; a label
// the asset lacks is left empty. The loader refuses a label too long for its bytes.
inline void CopyLabels(char* labels, const std::vector<std::string>& names, uint32_t count) {
  std::memset(labels, 0, static_cast<size_t>(count) * kAnimLabelSize);
  for (uint32_t i = 0; i < count && i < names.size(); ++i) {
    std::memcpy(labels + i * kAnimLabelSize, names[i].data(), names[i].size() < kAnimLabelSize ? names[i].size() : kAnimLabelSize - 1);
  }
}

// The value of a labelled asset row at index, 0 for one the row lacks.
inline int32_t ValueAt(const std::vector<int32_t>& values, uint32_t index) {
  return index < values.size() ? values[index] : 0;
}

// The tableEntry_s a list block holds.
inline tableEntry_s* Entry(void* block) {
  return static_cast<tableEntry_s*>(block);
}

// The aid string at index of an asset id array.
inline const char* AidAt(const assetIdArray_s* array, uint32_t index) {
  return reinterpret_cast<const char*>(array->aidList.base + array->aidList.blockSize * index);
}

// supportPinataTagIsUsable(tag): nonzero when the pinata of tag is in the game.
inline int32_t TagIsUsable(int32_t tag) {
  return support::supportPinataTagIsUsable(tag);
}

using asset::assetManCloseData;

// The inlined memcpy of a row, skipped when it would copy onto itself.
inline void CopyRow(void* dst, const void* src, uint32_t size) {
  if (dst != src) {
    std::memcpy(dst, src, size);
  }
}

using ds::IsUnownedBase;

// dsList2Destruct, inlined: the list's allocation kept as a spare or freed (not for a null or all ones base), the list
// cleared.
inline void List2Destruct(ds::dsList2_s* list) {
  if (list->base && !IsUnownedBase(list->base) && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
}

// assetIdArrayFree(array), inlined: the tree's node memory, its node stack, the id list and the array itself.
inline void AssetIdArrayFree(assetIdArray_s* array) {
  ds::dsMemoryContainer_s& memory = array->hashSortedTree.nodeMemory.memoryContainer;
  ds::dsMemoryContainerFreeAll(&memory, 1);
  uint8_t* const base = memory.firstUnit.base;
  memory.lastUnit = &memory.firstUnit;
  if (base != nullptr) {
    gl::glMemFree(base);
  }
  memory.firstUnit.base = nullptr;
  memory.firstUnit.top = nullptr;
  memory.firstUnit.sizeAllocated = 0;
  List2Destruct(&array->hashSortedTree.nodeStack);
  List2Destruct(&array->aidList);
  gl::glMemFree(array);
}

// dsList2Insert, inlined: a new block at the end of list, growing it by allocSize blocks when it is full (allocated
// when it has no data yet). Returns the block.
inline uint8_t* List2Insert(ds::dsList2_s* list) {
  if (list->top == list->max) {
    uint8_t* const data = list->base;
    const uint32_t used = static_cast<uint32_t>(list->top - data);
    const uint32_t size = static_cast<uint32_t>(list->allocSize) * static_cast<uint32_t>(list->blockSize) + used;
    uint8_t* const grown = static_cast<uint8_t*>(data != nullptr ? gl::glMemRealloc(data, size) : gl::glMemAlloc(size));
    list->base = grown;
    list->top = grown + used;
    list->max = grown + size;
  }
  uint8_t* const block = list->top;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = block + list->blockSize;
  return block;
}

// dsListInsert, inlined: a new block at the end of *listPtr, reallocating the list (header and data) by allocSize
// blocks when it is full. Returns the block.
inline uint8_t* ListInsert(Ptr<ds::dsList_s>* listPtr) {
  ds::dsList_s* list = *listPtr;
  if (list->top == list->max) {
    const uint32_t used = static_cast<uint32_t>(list->top - list->base);
    const uint32_t size = static_cast<uint32_t>(list->allocSize) * static_cast<uint32_t>(list->blockSize) + used;
    list = static_cast<ds::dsList_s*>(gl::glMemRealloc(list, size + ds::kListHeaderSize));
    *listPtr = list;
    uint8_t* const data = reinterpret_cast<uint8_t*>(list) + ds::kListHeaderSize;
    list->base = data;
    list->top = data + used;
    list->max = data + size;
  }
  uint8_t* const block = list->top;
  ++list->listSize;
  list->top = block + list->blockSize;
  return block;
}

// The binary search over count sorted blocks of blockSize bytes at base, keyed by their first word (signed), as the
// compiler inlined dsList2BinarySearch with meBinarySearchList. Returns the block of key, or null.
inline uint8_t* SearchEntries(uint8_t* base, uint32_t blockSize, int32_t count, int32_t key) {
  int32_t low = 0;
  int32_t high = count - 1;
  int32_t mid = high / 2;
  uint8_t* entry = count != 0 ? base + static_cast<uint32_t>(mid) * blockSize : nullptr;
  int32_t state = count != 0 ? 3 : -1;  // 0 found, 1 look lower, 2 look higher
  while (state > 0) {
    if (low > high) {
      return nullptr;
    }
    const int32_t entryKey = Read<int32_t>(entry);
    if (key < entryKey) {
      state = 1;
      high = mid - 1;
    } else if (key > entryKey) {
      state = 2;
      low = mid + 1;
    } else {
      state = 0;
    }
    mid = (high + low) / 2;
    entry = base + static_cast<uint32_t>(mid) * blockSize;
  }
  if (low > high || entry == nullptr) {
    return nullptr;
  }
  return entry;
}

// The block of the tag at key in the sorted dsList_s rows (meBinarySearch with meBinarySearchList), or null.
inline uint8_t* FindListRow(const ds::dsList_s* rows, int32_t* key) {
  if (!(rows->top > rows->base)) {
    return nullptr;
  }
  return static_cast<uint8_t*>(ds::meBinarySearch(rows, rows->base, rows->top - rows->blockSize, meBinarySearchList, key));
}

// The block of the tag at key in the sorted dsList2_s rows (dsList2BinarySearch with meBinarySearchList), or null.
inline uint8_t* FindList2Row(const ds::dsList2_s* rows, int32_t* key) {
  if (!(rows->top > rows->base)) {
    return nullptr;
  }
  return static_cast<uint8_t*>(ds::dsList2BinarySearch(rows, rows->base, rows->top - rows->blockSize, meBinarySearchList, key));
}

// The entries of a dsList2_s or dsList_s sorted by tag (qsort with meSortList), when it has any.
template <typename List>
void SortByTag(List* list) {
  if (list->top > list->base) {
    libcmt::qsort(list->base, list->listSize, list->blockSize, meSortList);
  }
}

// Frees the row of every tableEntry_s from first up to end.
inline void FreeEntryRows(uint8_t* first, uint8_t* end) {
  for (uint8_t* entry = first; entry < end; entry += sizeof(tableEntry_s)) {
    gl::glMemFree(Entry(entry)->data);
  }
}

// The index of the row block found in a list of blockSize blocks from base. A blockSize of 0 traps, as the original's
// twllei on the division does.
inline int32_t RowIndex(const uint8_t* found, const uint8_t* base, uint16_t blockSize) {
  const int32_t size = blockSize;
  const int32_t offset = static_cast<int32_t>(found - base);
  if (size == 0) {
    __builtin_trap();
  }
  return offset / size;
}

}  // namespace detip::native::table

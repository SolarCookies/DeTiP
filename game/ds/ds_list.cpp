// ds_list, native: growable arrays of fixed size blocks whose data follows the header, so they move when they grow.

#include "game/ds/ds_list.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::ds {

// dsListAllocX(blockSize, allocSize): a new empty list with room for allocSize blocks. It grows by allocSize blocks (10
// for 0); an allocSize over 0x10000 allocates in full but only counts 0x10000 of it.
dsList_s* dsListAllocX(int32_t blockSize, int32_t allocSize) {
  uint8_t* const block = static_cast<uint8_t*>(gl::glMemAlloc(static_cast<uint32_t>(blockSize) * static_cast<uint32_t>(allocSize) + kListHeaderSize));
  dsList_s* const list = reinterpret_cast<dsList_s*>(block);
  allocSize = std::min(allocSize, 0x10000);
  list->blockSize = static_cast<uint16_t>(blockSize);
  list->allocSize = static_cast<uint16_t>(allocSize == 0 ? 10 : allocSize);
  uint8_t* const data = block + kListHeaderSize;
  list->base = data;
  list->top = data;
  list->max = data + static_cast<uint32_t>(blockSize) * static_cast<uint32_t>(allocSize);
  list->listSize = 0;
  return list;
}
DETIP_NATIVE(sub_8220B0D0, dsListAllocX);

// dsListCopy(input, outputPtr): *outputPtr becomes a copy of input, in place when its allocation holds input's blocks,
// else freed and replaced by a clone. In place, its capacity is rounded down to whole blocks of input's size; a block
// size of 0 traps, as the original's division by zero does.
void dsListCopy(const dsList_s* input, Ptr<dsList_s>* outputPtr) {
  dsList_s* const output = *outputPtr;
  const uint32_t used = static_cast<uint32_t>(input->top - input->base);
  uint8_t* const data = output->base;
  const uint32_t capacity = static_cast<uint32_t>(output->max - data);
  if (capacity < used) {
    gl::glMemFree(output);
    *outputPtr = dsListCloneX(input);
    return;
  }
  const uint16_t blockSize = input->blockSize;
  output->top = data + used;
  output->blockSize = blockSize;
  if (blockSize == 0) {
    std::abort();
  }
  const uint32_t blocks = capacity / blockSize;
  output->max = data + static_cast<uint32_t>(input->blockSize) * blocks;
  output->listSize = input->listSize;
  const uint8_t* const source = input->base;
  if (used != 0 && data != source) {
    std::memcpy(data, source, used);
  }
}
DETIP_NATIVE(sub_8220B160, dsListCopy);

// dsListCloneX(list): a new list with list's blocks, allocation size and growth.
dsList_s* dsListCloneX(const dsList_s* list) {
  const uint32_t capacity = static_cast<uint32_t>(list->max - list->base);
  const uint32_t used = static_cast<uint32_t>(list->top - list->base);
  uint8_t* const block = static_cast<uint8_t*>(gl::glMemAlloc(capacity + kListHeaderSize));
  dsList_s* const clone = reinterpret_cast<dsList_s*>(block);
  uint8_t* const data = block + kListHeaderSize;
  clone->blockSize = list->blockSize;
  clone->allocSize = list->allocSize;
  clone->listSize = list->listSize;
  clone->base = data;
  clone->top = data + used;
  clone->max = data + capacity;
  const uint8_t* const source = list->base;
  if (used != 0 && data != source) {
    std::memcpy(data, source, used);
  }
  return clone;
}
DETIP_NATIVE(sub_8220B238, dsListCloneX);

// dsListInsertAndSetBlock(listPtr, block): a new block at the end, a copy of block, or cleared without one.
void* dsListInsertAndSetBlock(Ptr<dsList_s>* listPtr, const void* block) {
  void* const inserted = dsListInsert(listPtr);
  const uint16_t blockSize = (*listPtr)->blockSize;
  if (block == nullptr) {
    std::memset(inserted, 0, blockSize);
  } else if (blockSize != 0 && inserted != block) {
    std::memcpy(inserted, block, blockSize);
  }
  return inserted;
}
DETIP_NATIVE(sub_8220B2E8, dsListInsertAndSetBlock);

// meRealloc(list, extraUnits): list reallocated with room for extraUnits more blocks. Returns the moved list.
dsList_s* meRealloc(dsList_s* list, uint32_t extraUnits) {
  const uint32_t used = static_cast<uint32_t>(list->top - list->base);
  const uint32_t size = static_cast<uint32_t>(list->blockSize) * extraUnits + used;
  uint8_t* const block = static_cast<uint8_t*>(gl::glMemRealloc(list, size + kListHeaderSize));
  dsList_s* const moved = reinterpret_cast<dsList_s*>(block);
  uint8_t* const data = block + kListHeaderSize;
  moved->base = data;
  moved->top = data + used;
  moved->max = data + size;
  return moved;
}
DETIP_NATIVE(sub_8220B3C0, meRealloc);

// dsListInsert(listPtr): a new block at the end, growing the list by its allocSize when it is full. Returns the block.
void* dsListInsert(Ptr<dsList_s>* listPtr) {
  dsList_s* list = *listPtr;
  if (list->top == list->max) {
    list = meRealloc(list, list->allocSize);
    *listPtr = list;
  }
  uint8_t* const block = list->top;
  ++list->listSize;
  list->top = block + list->blockSize;
  return block;
}
DETIP_NATIVE(sub_8220B430, dsListInsert);

// dsListInsertAndClear(listPtr): a new cleared block at the end.
void* dsListInsertAndClear(Ptr<dsList_s>* listPtr) {
  void* const block = dsListInsert(listPtr);
  std::memset(block, 0, (*listPtr)->blockSize);
  return block;
}
DETIP_NATIVE(sub_8220B4A0, dsListInsertAndClear);

// dsListInsertAndClearBulk(listPtr, blockCount): blockCount new cleared blocks at the end. The list is always
// reallocated for them, full or not. Returns the first.
void* dsListInsertAndClearBulk(Ptr<dsList_s>* listPtr, uint32_t blockCount) {
  dsList_s* list = meRealloc(*listPtr, blockCount);
  const uint32_t bytes = static_cast<uint32_t>(list->blockSize) * blockCount;
  uint8_t* const first = list->top;
  *listPtr = list;
  std::memset(first, 0, bytes);
  list = *listPtr;
  list->top = first + bytes;
  list->listSize += blockCount;
  return first;
}
DETIP_NATIVE(sub_8220B530, dsListInsertAndClearBulk);

// dsListInsertAt(listPtr, index): a new block at index, the blocks from there on moved up one. At the end it is just an
// insert.
void* dsListInsertAt(Ptr<dsList_s>* listPtr, uint32_t index) {
  const uint32_t count = (*listPtr)->listSize;
  void* const inserted = dsListInsert(listPtr);
  if (index == count) {
    return inserted;
  }
  const dsList_s* const list = *listPtr;
  const uint32_t blockSize = list->blockSize;
  uint8_t* const data = list->base;
  const uint32_t span = static_cast<uint32_t>(list->top - data);
  uint8_t* const block = data + blockSize * index;
  std::memmove(block + blockSize, block, span - (index + 1) * blockSize);
  return block;
}
DETIP_NATIVE(sub_8220B5D0, dsListInsertAt);

// dsListRemoveBlock(list, block): block removed, the blocks after it moved down one.
void dsListRemoveBlock(dsList_s* list, void* block) {
  uint8_t* const at = static_cast<uint8_t*>(block);
  const uint32_t blockSize = list->blockSize;
  uint8_t* const last = list->top - blockSize;
  if (at < last) {
    std::memmove(at, at + blockSize, static_cast<size_t>(last - at));
  }
  uint8_t* const top = list->top;
  const uint16_t size = list->blockSize;
  --list->listSize;
  list->top = top - size;
}
DETIP_NATIVE(sub_8220B638, dsListRemoveBlock);

// dsListRemoveBlockQuick(list, block): block removed by moving the last block into its place.
void dsListRemoveBlockQuick(dsList_s* list, void* block) {
  uint8_t* const at = static_cast<uint8_t*>(block);
  const uint32_t blockSize = list->blockSize;
  uint8_t* const last = list->top - blockSize;
  if (at < last && blockSize != 0) {
    std::memcpy(at, last, blockSize);
  }
  uint8_t* const top = list->top;
  const uint16_t size = list->blockSize;
  --list->listSize;
  list->top = top - size;
}
DETIP_NATIVE(sub_8220B6A0, dsListRemoveBlockQuick);

// dsListIterateAll(list, iterateFunc, data): iterateFunc(block, data) for every block in order. The size and the end
// are read again after each call.
void dsListIterateAll(const dsList_s* list, dsListIterateFunc iterateFunc, void* data) {
  for (uint8_t* block = list->base; block < list->top; block += list->blockSize) {
    iterateFunc(block, data);
  }
}
DETIP_NATIVE(sub_8220B720, dsListIterateAll);

// meBinarySearch(list, low, high, searchFunc, data): the block from low to high (inclusive) that searchFunc(block,
// data) accepts (0), halving on 1 (look lower) and 2 (look higher). Returns null when the range empties or searchFunc
// returns anything else. A list of 0 byte blocks traps, as the original's division by zero does.
void* meBinarySearch(const dsList_s* list, void* low, void* high, dsListSearchFunc searchFunc, void* data) {
  uint8_t* first = static_cast<uint8_t*>(low);
  uint8_t* last = static_cast<uint8_t*>(high);
  for (;;) {
    const int32_t blockSize = list->blockSize;
    if (blockSize == 0) {
      std::abort();
    }
    const int32_t quotient = static_cast<int32_t>(last - first) / blockSize;
    const int32_t blocks = static_cast<int32_t>(static_cast<uint32_t>(quotient) + 1);
    if (blocks == 0) {
      return nullptr;
    }
    uint8_t* const block = first + static_cast<uint32_t>(blocks / 2) * static_cast<uint32_t>(blockSize);
    switch (searchFunc(block, data)) {
      case 0:
        return block;
      case 1:
        last = block - blockSize;
        break;
      case 2:
        first = block + blockSize;
        break;
      default:
        return nullptr;
    }
  }
}
DETIP_NATIVE(sub_8220B778, meBinarySearch);

// meListBinarySearchEquals(block, key): the search callback of the xui handle list on the first word: 0 for a match, 1
// when the key's word is below the block's (look lower), 2 above. meBinarySearch passes the block first.
int meListBinarySearchEquals(const uint32_t* block, const uint32_t* key) {
  const uint32_t a = *key;
  const uint32_t b = *block;
  if (a == b) {
    return 0;
  }
  return a < b ? 1 : 2;
}
DETIP_NATIVE(sub_82297C70, meListBinarySearchEquals);

// dsListQSort(a, b): the qsort comparison of the xui handle list on the first word: 0, 1 when a is above, -1 below.
int dsListQSort(const uint32_t* a, const uint32_t* b) {
  const uint32_t left = *a;
  const uint32_t right = *b;
  if (left == right) {
    return 0;
  }
  return left < right ? -1 : 1;
}
DETIP_NATIVE(sub_82297C98, dsListQSort);

}  // namespace detip::native::ds

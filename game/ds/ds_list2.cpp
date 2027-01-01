// ds_list2, native: growable arrays of fixed size blocks with the data in its own allocation, and a cache of spare
// small allocations for lists of 2 and 4 byte blocks.

#include "game/ds/ds_list2.h"

#include <cstdlib>
#include <cstring>

#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::ds {

namespace {

constexpr int kSpareSlots = 16;
constexpr int32_t kSmallestSpare = 4;
constexpr int32_t kLargestSpare = 2048;

// The slots for lists of blockSize byte blocks, or null for other sizes.
dsList2SpareList_s* SpareSlots(dsList2SpareLists_s& spare, int32_t blockSize) {
  if (blockSize == 2) {
    return spare.twoByte;
  }
  if (blockSize == 4) {
    return spare.fourByte;
  }
  return nullptr;
}

}  // namespace

dsList2SpareLists_s& dsList2SpareLists() {
  static dsList2SpareLists_s spare{};
  return spare;
}

// dsList2ConstructX(list, blockSize, allocSize, insertAndClear): list made for allocSize blocks (at most 0x10000) that
// grows by as many; with allocSize 0 nothing is allocated and it grows by 16. The allocation comes from the spare lists
// when one is big enough. With insertAndClear the list starts full of cleared blocks (a reused allocation is cleared in
// full).
void dsList2ConstructX(dsList2_s* list, int32_t blockSize, int32_t allocSize, int32_t insertAndClear) {
  if (allocSize > 0x10000) {
    allocSize = 0x10000;
  } else if (allocSize == 0) {
    list->blockSize = static_cast<uint16_t>(blockSize);
    list->base = nullptr;
    list->top = nullptr;
    list->max = nullptr;
    list->allocSize = 16;
    list->listSize = 0;
    return;
  }
  list->blockSize = static_cast<uint16_t>(blockSize);
  const uint16_t blocks = static_cast<uint16_t>(allocSize);
  list->allocSize = blocks;
  const uint32_t bytes = static_cast<uint32_t>(blockSize) * static_cast<uint32_t>(allocSize);

  dsList2SpareLists_s& spare = dsList2SpareLists();
  if (spare.enabled != 0) {
    bool reused = false;
    uint32_t size = 0;
    {
      std::lock_guard guard(spare.lock);
      if (dsList2SpareList_s* slots = SpareSlots(spare, blockSize)) {
        for (int i = 0; i < kSpareSlots; ++i) {
          if (slots[i].base != nullptr && slots[i].size >= static_cast<int32_t>(bytes)) {
            list->base = slots[i].base;
            size = static_cast<uint32_t>(slots[i].size);
            slots[i].base = nullptr;
            slots[i].size = 0;
            reused = true;
            break;
          }
        }
      }
    }
    if (reused) {
      uint8_t* const base = list->base;
      list->max = base + size;
      if (insertAndClear == 0) {
        list->top = base;
        list->listSize = 0;
        return;
      }
      std::memset(base, 0, size);
      list->listSize = blocks;
      list->top = list->base + bytes;
      return;
    }
  }

  if (insertAndClear != 0) {
    uint8_t* const base = static_cast<uint8_t*>(gl::glMemAllocCleared(bytes));
    list->listSize = blocks;
    list->base = base;
    list->max = base + bytes;
    list->top = base + bytes;
    return;
  }
  uint8_t* const base = static_cast<uint8_t*>(gl::glMemAlloc(bytes));
  list->base = base;
  list->max = base + bytes;
  list->top = base;
  list->listSize = 0;
}
DETIP_NATIVE(sub_8220BCA8, dsList2ConstructX);

// dsList2Destruct(list): the list's allocation kept as a spare or freed (not for a null or all ones base), and the
// list cleared.
void dsList2Destruct(dsList2_s* list) {
  if (list->base != nullptr && !IsUnownedBase(list->base) && meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
}
DETIP_NATIVE(sub_8220BEA0, dsList2Destruct);

// dsList2Clone(input, output, copyData): output constructed like input and given its blocks. The retail code always
// copies the data, whatever copyData says.
void dsList2Clone(const dsList2_s* input, dsList2_s* output, int32_t copyData) {
  dsList2ConstructX(output, input->blockSize, input->listSize, 0);
  output->allocSize = input->allocSize;
  dsList2Copy(input, output, 1);
}
DETIP_NATIVE(sub_8220BF10, dsList2Clone);

// dsList2Dupe(input, copyData): a new list like input, with its blocks (always, as dsList2Clone). Without a block size
// the new header is left as allocated before the copy, as in the original.
dsList2_s* dsList2Dupe(const dsList2_s* input, int32_t copyData) {
  const uint32_t count = input->listSize;
  const uint32_t blockSize = input->blockSize;
  dsList2_s* const output = static_cast<dsList2_s*>(gl::glMemAlloc(sizeof(dsList2_s)));
  if (static_cast<int32_t>(blockSize) > 0) {
    dsList2ConstructX(output, static_cast<int32_t>(blockSize), static_cast<int32_t>(count), 0);
  }
  output->allocSize = input->allocSize;
  dsList2Copy(input, output, 1);
  return output;
}
DETIP_NATIVE(sub_8220BF70, dsList2Dupe);

// dsList2Copy(input, output, copyData): output given input's blocks, sizes and growth; its allocation is replaced when
// smaller than input's. The data is always copied.
void dsList2Copy(const dsList2_s* input, dsList2_s* output, int32_t copyData) {
  const uint8_t* const inputBase = input->base;
  const uint32_t capacity = static_cast<uint32_t>(input->max - inputBase);
  uint8_t* const outputBase = output->base;
  const uint32_t used = static_cast<uint32_t>(input->top - inputBase);
  if (capacity > static_cast<uint32_t>(output->max - outputBase)) {
    if (outputBase != nullptr) {
      gl::glMemFree(outputBase);
    }
    output->base = static_cast<uint8_t*>(gl::glMemAlloc(capacity));
  }
  uint8_t* const base = output->base;
  output->top = base + used;
  output->max = base + capacity;
  if (used != 0) {
    const uint8_t* const source = input->base;
    if (base != source) {
      std::memcpy(base, source, used);
    }
  }
  output->blockSize = input->blockSize;
  output->allocSize = input->allocSize;
  output->listSize = input->listSize;
}
DETIP_NATIVE(sub_8220BFD8, dsList2Copy);

// dsList2GetLastBlockSafe(list): the last block, or null for an empty list.
void* dsList2GetLastBlockSafe(const dsList2_s* list) {
  uint8_t* const top = list->top;
  if (top == list->base) {
    return nullptr;
  }
  return top - list->blockSize;
}
DETIP_NATIVE(sub_8220C0A0, dsList2GetLastBlockSafe);

// dsList2InsertAndSetBlock(list, block): a new block at the end, a copy of block, or cleared without one.
void* dsList2InsertAndSetBlock(dsList2_s* list, const void* block) {
  void* const inserted = dsList2Insert(list);
  const uint16_t blockSize = list->blockSize;
  if (block == nullptr) {
    std::memset(inserted, 0, blockSize);
  } else if (blockSize != 0 && inserted != block) {
    std::memcpy(inserted, block, blockSize);
  }
  return inserted;
}
DETIP_NATIVE(sub_8220C0C8, dsList2InsertAndSetBlock);

// meRealloc(list, extraSize): the allocation grown (or made) for extraSize more blocks.
void meRealloc(dsList2_s* list, uint32_t extraSize) {
  uint8_t* const base = list->base;
  const uint32_t used = static_cast<uint32_t>(list->top - base);
  const uint32_t size = static_cast<uint32_t>(list->blockSize) * extraSize + used;
  uint8_t* const moved = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
  list->base = moved;
  list->top = moved + used;
  list->max = moved + size;
}
DETIP_NATIVE(sub_8220C198, meRealloc);

// dsList2Insert(list): a new block at the end, growing the list by its allocSize when it is full. Returns the block.
void* dsList2Insert(dsList2_s* list) {
  if (list->top == list->max) {
    meRealloc(list, list->allocSize);
  }
  uint8_t* const block = list->top;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = block + list->blockSize;
  return block;
}
DETIP_NATIVE(sub_8220C208, dsList2Insert);

// dsList2InsertAndClear(list): a new cleared block at the end (dsList2Insert inlined).
void* dsList2InsertAndClear(dsList2_s* list) {
  if (list->top == list->max) {
    meRealloc(list, list->allocSize);
  }
  uint8_t* const block = list->top;
  const uint16_t blockSize = list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = block + blockSize;
  std::memset(block, 0, blockSize);
  return block;
}
DETIP_NATIVE(sub_8220C268, dsList2InsertAndClear);

// dsList2InsertAt(list, index): a new block at index, the blocks from there on moved up one. At the end it is just an
// insert.
// Stage 1 not verified yet.
void* dsList2InsertAt(dsList2_s* list, uint32_t index) {
  const uint32_t count = list->listSize;
  void* const inserted = dsList2Insert(list);
  if (index == count) {
    return inserted;
  }
  const uint32_t blockSize = list->blockSize;
  uint8_t* const data = list->base;
  const uint32_t span = static_cast<uint32_t>(list->top - data);
  uint8_t* const block = data + blockSize * index;
  std::memmove(block + blockSize, block, span - (index + 1) * blockSize);
  return block;
}
DETIP_NATIVE(sub_8220C318, dsList2InsertAt);

// dsList2RemoveBlock(list, block): block removed, the blocks after it moved down one.
void dsList2RemoveBlock(dsList2_s* list, void* block) {
  uint8_t* const at = static_cast<uint8_t*>(block);
  const uint32_t blockSize = list->blockSize;
  uint8_t* const last = list->top - blockSize;
  if (at < last) {
    std::memmove(at, at + blockSize, static_cast<size_t>(last - at));
  }
  uint8_t* const top = list->top;
  const uint16_t size = list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize - 1);
  list->top = top - size;
}
DETIP_NATIVE(sub_8220C378, dsList2RemoveBlock);

// dsList2RemoveBlockQuick(list, block): block removed by moving the last block into its place.
void dsList2RemoveBlockQuick(dsList2_s* list, void* block) {
  uint8_t* const at = static_cast<uint8_t*>(block);
  const uint32_t blockSize = list->blockSize;
  uint8_t* const last = list->top - blockSize;
  if (at < last && blockSize != 0) {
    std::memcpy(at, last, blockSize);
  }
  uint8_t* const top = list->top;
  const uint16_t size = list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize - 1);
  list->top = top - size;
}
DETIP_NATIVE(sub_8220C3E8, dsList2RemoveBlockQuick);

// dsList2BinarySearch(list, low, high, searchFunc, data): the block from low to high (inclusive) that searchFunc(block,
// data) accepts (0), halving on 1 (look lower) and 2 (look higher). Returns null when the range empties or searchFunc
// returns anything else. The middle is found by an unsigned 32 bit division of the byte span by two blocks; a list of
// 0 byte blocks traps, as the original's division by zero does.
void* dsList2BinarySearch(const dsList2_s* list, void* low, void* high, dsListSearchFunc searchFunc, void* data) {
  uint8_t* first = static_cast<uint8_t*>(low);
  uint8_t* last = static_cast<uint8_t*>(high);
  for (;;) {
    const uint32_t blockSize = list->blockSize;
    const uint32_t span = blockSize + static_cast<uint32_t>(last - first);
    const uint32_t pair = blockSize << 1;
    if (pair == 0) {
      std::abort();
    }
    const uint32_t offset = (span / pair) * blockSize;
    if (static_cast<int32_t>(span) <= 0) {
      return nullptr;
    }
    uint8_t* const block = first + offset;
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
DETIP_NATIVE(sub_8220C470, dsList2BinarySearch);

// meKeepSpareList(list): keeps the list's allocation (4 to 2048 bytes, 2 or 4 byte blocks) in a free spare slot.
// Returns 1 when it was kept, so the caller must not free it.
int32_t meKeepSpareList(const dsList2_s* list) {
  const uint32_t size = static_cast<uint32_t>(list->max - list->base);
  if (size < static_cast<uint32_t>(kSmallestSpare) || size > static_cast<uint32_t>(kLargestSpare)) {
    return 0;
  }
  dsList2SpareLists_s& spare = dsList2SpareLists();
  if (spare.enabled == 0) {
    return 0;
  }
  std::lock_guard guard(spare.lock);
  if (dsList2SpareList_s* slots = SpareSlots(spare, list->blockSize)) {
    for (int i = 0; i < kSpareSlots; ++i) {
      if (slots[i].base == nullptr) {
        slots[i].size = static_cast<int32_t>(size);
        slots[i].base = list->base;
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8220C990, meKeepSpareList);

}  // namespace detip::native::ds

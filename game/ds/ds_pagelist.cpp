// ds_pagelist, native: fixed size blocks from a memory container, freed blocks queued for reuse.

#include "game/ds/ds_pagelist.h"

#include "game/ds/ds_memorycontainer.h"
#include "core/native.h"

namespace detip::native::ds {

// dsPageListInsert(list): a block: the first freed one (its queue node sits just past its in use word), else a new
// cleared one from the list's memory container.
void* dsPageListInsert(dsPageList_s* list) {
  dsLinkedQueueSentinel_s& free = list->freeListSentinel;
  dsLinkedQueueNode_s* const first = free.first;
  if (first == free.last) {
    free.last = nullptr;
  }
  if (first == nullptr) {
    return dsMemoryContainerAlloc(&list->memoryContainer, list->blockSize, 1, 1);
  }
  dsLinkedQueueNode_s* const next = first->next;
  first->next = nullptr;
  free.first = next;
  --list->numFreeBlocks;
  return PageListBlockOfFreeNode(first);
}
DETIP_NATIVE(sub_8220CF68, dsPageListInsert);

// dsPageListGetFirst(list, iter): the next block in use (first word nonzero) after iter's, moving on through the
// container's units as each runs out. Returns it and leaves iter on it, or null at the end.
uint8_t* dsPageListGetFirst(const dsPageList_s* list, dsPageListIter_s* iter) {
  const uint32_t blockSize = list->blockSize;
  dsMemoryContainerUnit_s* unit = iter->unit;
  uint8_t* block = iter->data + blockSize;
  iter->data = block;
  uint8_t* end = unit->top;
  while (block != nullptr) {
    if (block >= end) {
      dsMemoryContainerUnit_s* const next = UnitOfNode(unit->node.nextPtr);
      iter->unit = next;
      if (next == nullptr) {
        block = nullptr;
        break;
      }
      block = next->base;
      unit = next;
      if (block == nullptr || block >= next->top) {
        block = nullptr;
        break;
      }
      end = next->top;
    }
    if (PageListInUseWord(block) != 0) {
      break;
    }
    block += blockSize;
  }
  iter->data = block;
  return block;
}
DETIP_NATIVE(sub_8220CFC8, dsPageListGetFirst);

}  // namespace detip::native::ds

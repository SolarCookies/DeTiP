// ds_dynamiclist, native: a dsList_s of blocks whose removed blocks are reused, through a list of their offsets.

#include "game/ds/ds_dynamiclist.h"

#include <cstring>

#include "game/ds/ds_list.h"
#include "core/native.h"

namespace detip::native::ds {

// dsDynamicListInsert(list): a block for a new entry: the last freed one when there is one (its byte offset taken off
// the free list), else a new block at the end of the data list.
void* dsDynamicListInsert(dsDynamicList_s* list) {
  dsList_s* const free = list->freeList;
  if (free->top == free->base) {
    return dsListInsert(&list->dataList);
  }
  uint8_t* const last = free->top - free->blockSize;
  uint32_t offset;
  std::memcpy(&offset, last, sizeof(offset));
  dsListRemoveBlock(free, last);
  return list->dataList->base + offset;
}
DETIP_NATIVE(sub_8220AB48, dsDynamicListInsert);

}  // namespace detip::native::ds

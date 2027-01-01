// imap_cellitem_source, native: the source items of a map, the items that give off influence.

#include <cstdint>
#include <cstring>

#include "game/ds/ds_list.h"
#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "core/native.h"

namespace detip::native::imap {

// imapCellItemSourceDestroy(data, item): item unlinked from its neighbours and its block handed back to its item list
// (its offset from the list's base appended to the list's free blocks).
void imapCellItemSourceDestroy(imapData_s* data, const imapCellItem_s* item) {
  ds::dsDynamicList_s* const items = data->itemData[item->type];
  const int32_t prev = item->prevItem;
  if (prev >= 0) {
    CellItem(data, item->type, prev)->nextItem = item->nextItem;
  }
  const int32_t next = item->nextItem;
  if (next >= 0) {
    CellItem(data, item->type, next)->prevItem = item->prevItem;
  }
  const uint8_t* const base = items->dataList->base;
  void* const block = ds::dsListInsert(&items->freeList);
  const uint32_t offset = static_cast<uint32_t>(reinterpret_cast<const uint8_t*>(item) - base);
  std::memcpy(block, &offset, sizeof(offset));
}
DETIP_NATIVE(sub_824F4000, imapCellItemSourceDestroy);

}  // namespace detip::native::imap

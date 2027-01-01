// imap_cellitem, native: the items of a map cell (sources and inhibitors), chained per cell and type, and how they are
// saved.

#include <cstdint>

#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::imap {

// imapCellItemIndexAddItem(data, index, item): item put first in its cell's chain of items of its type. A list of 0
// byte blocks traps, as the original's division by zero does.
void imapCellItemIndexAddItem(const imapData_s* data, imapCellItemIndex_s* index, imapCellItem_s* item) {
  const int32_t first = index->index[item->type];
  const ds::dsList_s* items = ItemList(data, item->type);
  const int32_t position = BlockIndex(items, item);
  if (first >= 0) {
    Block<imapCellItem_s>(items, static_cast<uint32_t>(first))->prevItem = static_cast<int16_t>(position);
  }
  item->nextItem = static_cast<int16_t>(first);
  index->index[item->type] = static_cast<int16_t>(position);
}
DETIP_NATIVE(sub_824F1A60, imapCellItemIndexAddItem);

// imapCellItemIndex_Serialise(stream, index): both first items, saved as a loop under one name, and the freshness.
int32_t imapCellItemIndex_Serialise(serialise::serialiseStream_s* stream, imapCellItemIndex_s* index) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapCellItemIndex_s));
  stream->isSerialisingLoop = 1;
  for (int16_t& first : index->index) {
    RWShort(stream, &first, "index");
  }
  stream->isSerialisingLoop = 0;
  RWFloat(stream, &index->freshness, "freshness");
  return 1;
}
DETIP_NATIVE(sub_824F1AD0, imapCellItemIndex_Serialise);

// imapCellItem_Serialise(stream, item): the links, the type (its result not kept) and the position.
int32_t imapCellItem_Serialise(serialise::serialiseStream_s* stream, imapCellItem_s* item) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapCellItem_s));
  RWShort(stream, &item->prevItem, "prevItem");
  RWShort(stream, &item->nextItem, "nextItem");
  RWIntLeaveSuccess(stream, &item->type, "type");
  RWStructure(stream, &item->wp, "wp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824F1BD8, imapCellItem_Serialise);

}  // namespace detip::native::imap

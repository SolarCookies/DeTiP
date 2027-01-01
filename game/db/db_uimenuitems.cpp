// db_uimenuitems, native: the UI menu items assets (dbUIMenuItems_s, filled by the uimenuitems loader from the
// installed json).

#include "game/db/db.h"

#include "core/native.h"

namespace detip::native::db {

// dbUIMenuItemsGetNextItemByType(items, item, itemType): the first item of the kind after `item` (an item of
// items->items), null when none follows. Stage 1 stepped the asset's op codes by their sizes (rounded up to 8) until
// one of kind 3 or the Null that ended the script, ignoring itemType (every caller passes 3 and the compiler built it
// in); natively the record's items are walked and the kind asked for is the one looked for, which is the same for
// every caller.
const dbUIMenuItem_s* dbUIMenuItemsGetNextItemByType(const dbUIMenuItems_s* items, const dbUIMenuItem_s* item, int32_t itemType) {
  const dbUIMenuItem_s* const end = items->items.data() + items->items.size();
  for (const dbUIMenuItem_s* next = item + 1; next < end; ++next) {
    if (next->itemEnum == itemType) {
      return next;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821FF208, dbUIMenuItemsGetNextItemByType);

}  // namespace detip::native::db

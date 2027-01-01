// db_memtable, native: tables that map lookups to physical memory, range by range.

#include "game/db/db.h"

#include "core/native.h"

namespace detip::native::db {

// dbMemTableGetPhysicalAddressFromLookup(header, lookup): the address of a lookup: the start of the range holding it
// plus its offset in the range, or null past the last range.
uint8_t* dbMemTableGetPhysicalAddressFromLookup(const dbMemTable_s* header, uint32_t lookup) {
  const dbMemTableUnit_s* units = reinterpret_cast<const dbMemTableUnit_s*>(header + 1);
  const uint32_t count = header->numEntries;
  uint32_t end = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t start = end;
    end += units[i].numEntries;
    if (lookup < end) {
      return units[i].address + (lookup - start);
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821FB240, dbMemTableGetPhysicalAddressFromLookup);

}  // namespace detip::native::db

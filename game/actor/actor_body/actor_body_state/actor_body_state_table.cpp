// actor_body_state_table, native: a body's state table: an entry by state id.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// actorBodyStateTableFindEntry(table, id): the table's entry for the state id (its name found by a binary search over
// the entries, which are sorted by name), or null when the table is missing or empty or has no entry for it.
actorBodyStateTableEntry_s* actorBodyStateTableFindEntry(const actorBodyStateTable_s* table, uint32_t id) {
  if (table == nullptr) {
    return nullptr;
  }
  const char* name = actorBodyStateIdGetName(id);
  int32_t high = static_cast<int32_t>(table->numEntries) - 1;
  int32_t low = 0;
  if (high < 0) {
    return nullptr;
  }
  actorBodyStateTableEntry_s* entries = table->entries;
  do {
    const int32_t middle = (low + high) >> 1;
    actorBodyStateTableEntry_s* entry = entries + middle;
    const int32_t order = gl::glStringCompare(entry->stateId, name);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return entry;
    }
  } while (low <= high);
  return nullptr;
}
DETIP_NATIVE(sub_821A5100, actorBodyStateTableFindEntry);

}  // namespace detip::native::actor

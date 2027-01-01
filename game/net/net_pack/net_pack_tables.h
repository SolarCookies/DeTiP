#pragma once

// net_pack_tables, native only: the pack instances and entry tables other modules read in place on the guest, by their
// guest addresses (net_pack_tables.cpp). The accessors each module's pending header declares for them are in
// net_pack_access.cpp.

#include <cstdint>

#include "game/net/net_types.h"

namespace detip::native::net {

netPackEntry_s* netPackTablesGetEntries(uint32_t address);
netPackInst_s* netPackTablesGetPack(uint32_t address);
void netPackInitGuestPackTable(uint32_t instance, uint32_t entries, uint32_t count);

}  // namespace detip::native::net

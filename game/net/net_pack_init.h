#pragma once

// net_pack_init, native: a net pack set up over a module's own entries.

#include <cstdint>

namespace detip::native::net {

// The pack over `count` entries from `entries`: each entry's values worked out, then the pack's bit offsets
// (netPackInstInit without its copy of the entries, inlined by every InitDataTable). A template because the modules
// know the two structures by different names.
template <typename Pack, typename Entry>
void InitPack(Pack* pack, Entry* entries, uint32_t count) {
  pack->numOfEntries = count;
  pack->firstEntry = entries;
  pack->sizeInBits = 0;
  pack->sizeInBytes = 0;
  for (uint32_t entry = 0; entry < count; ++entry) {
    meNetPackSetValues(&entries[entry]);
  }
  meNetPackRecalculateBitOffsets(pack);
}

}  // namespace detip::native::net

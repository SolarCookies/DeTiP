// net_pack_access_pinata, native only: netPackPinataGetLivePack, net_pack.h's netPackPinataGetPack under the type live's callers know its packs by. It differs
// from net_pack.h's only in what it returns, so it needs a file that does not include that header. See
// net_pack_access.cpp.

#include <cstdint>

#include "game/net/net_pack/net_pack_tables.h"

namespace detip::native::live {

struct netPackInst_s;

}  // namespace detip::native::live

namespace detip::native::net {

// The pack at a byte offset of the pinata pack workspace (0x83DBE370).
live::netPackInst_s* netPackPinataGetLivePack(uint32_t offset) {
  constexpr uint32_t kPinataPacks = 0x83DBE370;
  return reinterpret_cast<live::netPackInst_s*>(netPackTablesGetPack(kPinataPacks + offset));
}

}  // namespace detip::native::net

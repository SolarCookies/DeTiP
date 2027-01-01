// net_sync_bif_prodpointgeneric, native: a produce point's generic pack, the live version.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/support/support_pinata_avatar_types.h"

namespace detip::native::net {

// netSyncBifProdPointGenericPack(prodPoint, buffer, offset): the produce point's growth and delay durations, delay
// timer, locator count, whether it produces by itself and the produce's tag, written at *offset, which moves past them.
void netSyncBifProdPointGenericPack(support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset) {
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->prodPointGeneric;
  const uint32_t flag = prodPoint->selfProduce != 0 ? 1u : 0u;
  netPackInstCompressTo(pack, buffer, &prodPoint->growthDuration, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->delayDuration, 1u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->delayTimer, 2u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->locatorCount, 3u, *offset);
  netPackInstCompressTo(pack, buffer, &flag, 4u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->tag, 5u, *offset);
  *offset += pack->sizeInBits;
}
DETIP_NATIVE(sub_824FE8A8, netSyncBifProdPointGenericPack);

}  // namespace detip::native::net

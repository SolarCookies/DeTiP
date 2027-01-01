// net_sync_bif_doprodpointgeneric, native: a produce point's generic pack, the version 1 dynamic object version, with
// its produce by game id.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

// netSyncBifDOV1ProdPointGenericPack(prodPoint, buffer, offset): the produce point written at *offset, which moves past
// it.
void netSyncBifDOV1ProdPointGenericPack(support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  BifDOProdPointGenericPack(&workspace->dov1ProdPointGeneric, &workspace->dov1ProdPointGenericAvatar, prodPoint, buffer, offset);
}
DETIP_NATIVE(sub_824FBAC8, netSyncBifDOV1ProdPointGenericPack);

// netSyncBifDOV1ProdPointGenericUnpack(params, buffer, offset): the produce point read into its generic create params.
void netSyncBifDOV1ProdPointGenericUnpack(netSyncBifDOProdPointGenericParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  BifDOProdPointGenericUnpack(&workspace->dov1ProdPointGeneric, &workspace->dov1ProdPointGenericAvatar, params, buffer, offset);
}
DETIP_NATIVE(sub_824FBC70, netSyncBifDOV1ProdPointGenericUnpack);

}  // namespace detip::native::net

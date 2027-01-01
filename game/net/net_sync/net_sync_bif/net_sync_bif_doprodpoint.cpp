// net_sync_bif_doprodpoint, native: a produce point part's create pack, the version 1 dynamic object version: its mode
// and timer, then its produce point with its produce.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 1 produce point pack's entries (0x82BBF7B0).
constexpr netPackEntry_s kProdPointEntries[] = {U32Entry(0u, 8u), FloatEntry(9, 0.0f, 500.0f)};

}  // namespace

// netSyncBifDOV1ProdPointInit(): the version 1 produce point pack.
void netSyncBifDOV1ProdPointInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov1ProdPoint, kProdPointEntries);
}
DETIP_NATIVE(sub_824FB8B8, netSyncBifDOV1ProdPointInit);

// _netSyncBifDOV1ProdPointGetCreateSize(obj): the bits of the produce point's create pack, with its produce's ids.
uint32_t _netSyncBifDOV1ProdPointGetCreateSize(const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return BifDOProdPointGetCreateSize(&workspace->dov1ProdPoint, &workspace->dov1ProdPointGeneric, &workspace->dov1ProdPointGenericAvatar, reinterpret_cast<const bif::bifPartProdPointInst_s*>(obj));
}
DETIP_NATIVE(sub_824FB920, _netSyncBifDOV1ProdPointGetCreateSize);

// _netSyncBifDOV1ProdPointPackCreate(obj, buffer, offset): the mode and timer, then the produce point, written at
// *offset.
void _netSyncBifDOV1ProdPointPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartProdPointInst_s* part = reinterpret_cast<bif::bifPartProdPointInst_s*>(obj);
  BifProdPointPackCreate(&netSyncBifGetWorkspace()->dov1ProdPoint, part, buffer, offset);
  netSyncBifDOV1ProdPointGenericPack(part->producer, buffer, offset);
}
DETIP_NATIVE(sub_824FB970, _netSyncBifDOV1ProdPointPackCreate);

// _netSyncBifDOV1ProdPointUnpackCreate(obj, params, buffer, offset): the mode and timer read into the create params,
// then the produce point into its generic create params.
void _netSyncBifDOV1ProdPointUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifDOProdPointCreateParams_s* create = reinterpret_cast<netSyncBifDOProdPointCreateParams_s*>(params);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->dov1ProdPoint;
  netPackInstCompressFrom(pack, buffer, &create->mode, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->immaturityTimer, 1u, *offset);
  *offset += pack->sizeInBits;
  netSyncBifDOV1ProdPointGenericUnpack(&create->generic, buffer, offset);
}
DETIP_NATIVE(sub_824FB9E8, _netSyncBifDOV1ProdPointUnpackCreate);

}  // namespace detip::native::net

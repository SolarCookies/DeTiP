// net_sync_bif_dov2prodpoint, native: a produce point part's create pack, the version 2 dynamic object version, and the
// create execute both dynamic object versions use.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 2 produce point pack's entries (0x82BBF0C8).
constexpr netPackEntry_s kProdPointEntries[] = {U32Entry(0u, 8u), FloatEntry(9, 0.0f, 500.0f)};

}  // namespace

// _netSyncBifDOV2ProdPointCreateExecute(obj, params): the part's mode and timer taken from its create params, then its
// produce point made from the generic create params (the scene and the params only flag from the part's params). It
// sits after the version 1 unpack; both dynamic object versions use it. Returns obj.
obj::objInst_s* _netSyncBifDOV2ProdPointCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartProdPointInst_s* part = reinterpret_cast<bif::bifPartProdPointInst_s*>(obj);
  netSyncBifDOProdPointCreateParams_s* create = reinterpret_cast<netSyncBifDOProdPointCreateParams_s*>(params);
  _netSyncBifPartCreateExecute(obj, params);
  support::supportPinataAvatarProducePoint_s* prodPoint = part->producer;
  part->mode = create->mode;
  part->immaturityTimer = create->immaturityTimer;
  app::appScene_s* scene = create->part.scene;
  const int32_t createForParams = static_cast<int32_t>((create->part.generic.properties >> 8) & 1u);
  netSyncBifDOV2ProdPointGenericExecute(prodPoint, &create->generic, scene, createForParams);
  return obj;
}
DETIP_NATIVE(sub_824FBA60, _netSyncBifDOV2ProdPointCreateExecute);

// netSyncBifDOV2ProdPointInit(): the version 2 produce point pack.
void netSyncBifDOV2ProdPointInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov2ProdPoint, kProdPointEntries);
}
DETIP_NATIVE(sub_824FD310, netSyncBifDOV2ProdPointInit);

// _netSyncBifDOV2ProdPointGetCreateSize(obj): the bits of the produce point's create pack, with its produce's ids.
uint32_t _netSyncBifDOV2ProdPointGetCreateSize(const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return BifDOProdPointGetCreateSize(&workspace->dov2ProdPoint, &workspace->dov2ProdPointGeneric, &workspace->dov2ProdPointGenericAvatar, reinterpret_cast<const bif::bifPartProdPointInst_s*>(obj));
}
DETIP_NATIVE(sub_824FD378, _netSyncBifDOV2ProdPointGetCreateSize);

// _netSyncBifDOV1ProdPointGetCreateParamsSize(params): the size of a dynamic object produce point's create params (232
// bytes on the guest). (The beta names it version 1 too, in this file.)
uint32_t _netSyncBifDOV1ProdPointGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifDOProdPointCreateParams_s));
}
DETIP_NATIVE(sub_824FD3C8, _netSyncBifDOV1ProdPointGetCreateParamsSize);

// _netSyncBifDOV2ProdPointPackCreate(obj, buffer, offset): the mode and timer, then the produce point, written at
// *offset.
void _netSyncBifDOV2ProdPointPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartProdPointInst_s* part = reinterpret_cast<bif::bifPartProdPointInst_s*>(obj);
  BifProdPointPackCreate(&netSyncBifGetWorkspace()->dov2ProdPoint, part, buffer, offset);
  netSyncBifDOV2ProdPointGenericPack(part->producer, buffer, offset);
}
DETIP_NATIVE(sub_824FD3D0, _netSyncBifDOV2ProdPointPackCreate);

// _netSyncBifDOV2ProdPointUnpackCreate(obj, params, buffer, offset): the mode and timer read into the create params,
// then the produce point into its generic create params.
void _netSyncBifDOV2ProdPointUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifDOProdPointCreateParams_s* create = reinterpret_cast<netSyncBifDOProdPointCreateParams_s*>(params);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->dov2ProdPoint;
  netPackInstCompressFrom(pack, buffer, &create->mode, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->immaturityTimer, 1u, *offset);
  *offset += pack->sizeInBits;
  netSyncBifDOV2ProdPointGenericUnpack(&create->generic, buffer, offset);
}
DETIP_NATIVE(sub_824FD448, _netSyncBifDOV2ProdPointUnpackCreate);

}  // namespace detip::native::net

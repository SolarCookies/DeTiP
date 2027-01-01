// net_sync_bif_dopart, native: a part's create pack, the version 1 dynamic object version: whether it is fully grown
// and whether it is stunted.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

// _netSyncBifDOV1PartGetCreateSize(obj): the bits of the part's create pack.
uint32_t _netSyncBifDOV1PartGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->dov1Part.sizeInBits;
}
DETIP_NATIVE(sub_824FB7A8, _netSyncBifDOV1PartGetCreateSize);

// _netSyncBifDOV1PartPackCreate(obj, buffer, offset): the part's flags written at *offset.
void _netSyncBifDOV1PartPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPartPackCreate(&netSyncBifGetWorkspace()->dov1Part, reinterpret_cast<bif::bifPartInst_s*>(obj), buffer, offset);
}
DETIP_NATIVE(sub_824FB7B8, _netSyncBifDOV1PartPackCreate);

// _netSyncBifDOV1PartUnpackCreate(obj, params, buffer, offset): the part's flags read into its create params.
void _netSyncBifDOV1PartUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifPartUnpackCreate(&netSyncBifGetWorkspace()->dov1Part, reinterpret_cast<netSyncBifPartCreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_824FB848, _netSyncBifDOV1PartUnpackCreate);

}  // namespace detip::native::net

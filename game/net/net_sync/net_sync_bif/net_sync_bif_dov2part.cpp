// net_sync_bif_dov2part, native: a part's create pack, the version 2 dynamic object version: whether it is fully grown
// and whether it is stunted.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

// _netSyncBifDOV2PartGetCreateSize(obj): the bits of the part's create pack.
uint32_t _netSyncBifDOV2PartGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->dov2Part.sizeInBits;
}
DETIP_NATIVE(sub_824FD200, _netSyncBifDOV2PartGetCreateSize);

// _netSyncBifDOV2PartPackCreate(obj, buffer, offset): the part's flags written at *offset.
void _netSyncBifDOV2PartPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPartPackCreate(&netSyncBifGetWorkspace()->dov2Part, reinterpret_cast<bif::bifPartInst_s*>(obj), buffer, offset);
}
DETIP_NATIVE(sub_824FD210, _netSyncBifDOV2PartPackCreate);

// _netSyncBifDOV2PartUnpackCreate(obj, params, buffer, offset): the part's flags read into its create params.
void _netSyncBifDOV2PartUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifPartUnpackCreate(&netSyncBifGetWorkspace()->dov2Part, reinterpret_cast<netSyncBifPartCreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_824FD2A0, _netSyncBifDOV2PartUnpackCreate);

}  // namespace detip::native::net

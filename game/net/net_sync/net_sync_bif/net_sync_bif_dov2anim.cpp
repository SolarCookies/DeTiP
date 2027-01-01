// net_sync_bif_dov2anim, native: an anim's create pack, the version 2 dynamic object version (without the cycle duration
// scale).

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

// _netSyncBifDOV2AnimPackCreate(anim, buffer, offset, isAnimComplete): the version 2 anim pack.
void _netSyncBifDOV2AnimPackCreate(bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete) {
  BifAnimPackCreate(&netSyncBifGetWorkspace()->dov2Anim, anim, buffer, offset, isAnimComplete, false);
}
DETIP_NATIVE(sub_824FC2D0, _netSyncBifDOV2AnimPackCreate);

// _netSyncBifDOV2AnimUnpackCreate(params, buffer, offset): the version 2 anim pack read into the anim state.
void _netSyncBifDOV2AnimUnpackCreate(bif::bifAnimState_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifAnimUnpackCreate(&netSyncBifGetWorkspace()->dov2Anim, params, nullptr, buffer, offset);
}
DETIP_NATIVE(sub_824FC4D8, _netSyncBifDOV2AnimUnpackCreate);

}  // namespace detip::native::net

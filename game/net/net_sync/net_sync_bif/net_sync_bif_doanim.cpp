// net_sync_bif_doanim, native: an anim's create pack, the version 1 dynamic object version (without the cycle duration
// scale).

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

// _netSyncBifDOV1AnimPackCreate(anim, buffer, offset, isAnimComplete): the version 1 anim pack.
void _netSyncBifDOV1AnimPackCreate(bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete) {
  BifAnimPackCreate(&netSyncBifGetWorkspace()->dov1Anim, anim, buffer, offset, isAnimComplete, false);
}
DETIP_NATIVE(sub_824FAA20, _netSyncBifDOV1AnimPackCreate);

// _netSyncBifDOV1AnimUnpackCreate(params, buffer, offset): the version 1 anim pack read into the anim state.
void _netSyncBifDOV1AnimUnpackCreate(bif::bifAnimState_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifAnimUnpackCreate(&netSyncBifGetWorkspace()->dov1Anim, params, nullptr, buffer, offset);
}
DETIP_NATIVE(sub_824FAC28, _netSyncBifDOV1AnimUnpackCreate);

}  // namespace detip::native::net

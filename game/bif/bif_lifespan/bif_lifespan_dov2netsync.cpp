// bif_lifespan_dov2netsync, native: the lifespan's fields in the dynamic object version 2 pack: the four stage timers, the mode and the
// previous mode.

#include "core/native.h"
#include "game/bif/bif_lifespan/bif_lifespan_netsync.h"

namespace detip::native::bif {

// bifLifespanDOV2NetSyncCompressTo(lifespan, buffer, offset): the six fields packed at *offset, which moves past the
// pack.
void bifLifespanDOV2NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset) {
  bifLifespanNetSyncPackFields(bifLifespanDOV2NetSyncGetPack(), lifespan, buffer, offset);
}
DETIP_NATIVE(sub_822B26C0, bifLifespanDOV2NetSyncCompressTo);

// bifLifespanDOV2NetSyncCompressFrom(params, buffer, offset): the same six fields unpacked into the params.
void bifLifespanDOV2NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset) {
  bifLifespanNetSyncUnpackFields(bifLifespanDOV2NetSyncGetPack(), lifespan, buffer, offset);
}
DETIP_NATIVE(sub_822B2788, bifLifespanDOV2NetSyncCompressFrom);

}  // namespace detip::native::bif

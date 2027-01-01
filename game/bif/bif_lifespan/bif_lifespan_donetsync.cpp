// bif_lifespan_donetsync, native: the lifespan's fields in the dynamic object version 1 pack: the four stage timers, the mode and the
// previous mode.

#include "core/native.h"
#include "game/bif/bif_lifespan/bif_lifespan_netsync.h"

namespace detip::native::bif {

// bifLifespanDOV1NetSyncCompressTo(lifespan, buffer, offset): the six fields packed at *offset, which moves past the
// pack.
void bifLifespanDOV1NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset) {
  bifLifespanNetSyncPackFields(bifLifespanDOV1NetSyncGetPack(), lifespan, buffer, offset);
}
DETIP_NATIVE(sub_822B2530, bifLifespanDOV1NetSyncCompressTo);

// bifLifespanDOV1NetSyncCompressFrom(params, buffer, offset): the same six fields unpacked into the params.
void bifLifespanDOV1NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset) {
  bifLifespanNetSyncUnpackFields(bifLifespanDOV1NetSyncGetPack(), lifespan, buffer, offset);
}
DETIP_NATIVE(sub_822B25F8, bifLifespanDOV1NetSyncCompressFrom);

}  // namespace detip::native::bif

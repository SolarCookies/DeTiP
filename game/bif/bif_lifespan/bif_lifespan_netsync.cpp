// bif_lifespan_netsync, native: the lifespan's fields in the live pack: the four stage timers, the mode and the
// previous mode.

#include "core/native.h"
#include "game/bif/bif_lifespan/bif_lifespan_netsync.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/net/net_pack.h"
#include "game/net/net_pack/net_pack_tables.h"

namespace detip::native::bif {

namespace {

// The lifespan's live, version 1 and version 2 packs: the guest's g_bifLifespanNetSyncPack and its versions, which
// gameLiveMainInit sets up (version 1 without entries, as retail leaves it) and the plants', trees' and vegetables'
// create sizes count. One instance each, the net pack tables'.
constexpr uint32_t kLifespanPack = 0x83DBD588;
constexpr uint32_t kLifespanDOV1Pack = 0x83DBD568;
constexpr uint32_t kLifespanDOV2Pack = 0x83DBD578;

}  // namespace

net::netPackInst_s* bifLifespanNetSyncGetPack() {
  return net::netPackTablesGetPack(kLifespanPack);
}

net::netPackInst_s* bifLifespanDOV1NetSyncGetPack() {
  return net::netPackTablesGetPack(kLifespanDOV1Pack);
}

net::netPackInst_s* bifLifespanDOV2NetSyncGetPack() {
  return net::netPackTablesGetPack(kLifespanDOV2Pack);
}

// The timers until old age, dieing and dead, the excluded surface time, the mode and the previous mode packed at
// *offset, which moves past the pack.
void bifLifespanNetSyncPackFields(const net::netPackInst_s* pack, bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset) {
  const void* fields[] = {&lifespan->timeUntilOldAge, &lifespan->timeUntilDieing, &lifespan->timeUntilDead, &lifespan->excludedSurfaceTime, &lifespan->mode, &lifespan->prevMode};
  for (uint32_t index = 0; index < 6; ++index) {
    net::netPackInstCompressTo(pack, buffer, fields[index], index, *offset);
  }
  *offset += pack->sizeInBits;
}

// The same six fields unpacked.
void bifLifespanNetSyncUnpackFields(const net::netPackInst_s* pack, entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset) {
  void* fields[] = {&lifespan->timeUntilOldAge, &lifespan->timeUntilDieing, &lifespan->timeUntilDead, &lifespan->excludedSurfaceTime, &lifespan->mode, &lifespan->prevMode};
  for (uint32_t index = 0; index < 6; ++index) {
    net::netPackInstCompressFrom(pack, buffer, fields[index], index, *offset);
  }
  *offset += pack->sizeInBits;
}

// bifLifespanNetSyncCompressTo(lifespan, buffer, offset): the six fields packed at *offset, which moves past the
// pack.
void bifLifespanNetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset) {
  bifLifespanNetSyncPackFields(bifLifespanNetSyncGetPack(), lifespan, buffer, offset);
}
DETIP_NATIVE(sub_822B2850, bifLifespanNetSyncCompressTo);

// bifLifespanNetSyncCompressFrom(params, buffer, offset): the same six fields unpacked into the params.
void bifLifespanNetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset) {
  bifLifespanNetSyncUnpackFields(bifLifespanNetSyncGetPack(), lifespan, buffer, offset);
}
DETIP_NATIVE(sub_822B2918, bifLifespanNetSyncCompressFrom);

}  // namespace detip::native::bif

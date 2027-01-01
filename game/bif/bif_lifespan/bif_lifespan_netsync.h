#pragma once

// bif_lifespan net sync, native: a lifespan's fields in the live, version 1 and version 2 create packs (stage 1
// game/bif/bif_lifespan/): the four stage timers, the mode and the previous mode. The three packs are the lifespan's
// own; gameLiveMainInit sets them up (their guest instances are 0x83DBD588, 0x83DBD568 and 0x83DBD578).

#include <cstdint>

#include "game/bif/bif_types.h"
#include "game/net/net_types.h"

namespace detip::native::entity::plant {

struct plantLifespanSync_s;  // the six fields unpacked (entity_avatar_pinata_bifplant_create.h)

}  // namespace detip::native::entity::plant

namespace detip::native::bif {

net::netPackInst_s* bifLifespanNetSyncGetPack();
net::netPackInst_s* bifLifespanDOV1NetSyncGetPack();
net::netPackInst_s* bifLifespanDOV2NetSyncGetPack();

void bifLifespanNetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanNetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV1NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV1NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV2NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV2NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);

// The six fields through a pack, as every version writes and reads them.
void bifLifespanNetSyncPackFields(const net::netPackInst_s* pack, bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanNetSyncUnpackFields(const net::netPackInst_s* pack, entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::bif

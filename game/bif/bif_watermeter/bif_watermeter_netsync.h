#pragma once

// bif_watermeter net sync, native: a plant's watering sent to the other boxes of the session (stage 1
// game/bif/bif_watermeter/bif_watermeter_netsync.cpp).

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::platform::online {

struct liveMsg_s;

}  // namespace detip::native::platform::online

namespace detip::native::bif {

void bifWatermeterNetSyncSendWaterLevel(avatar::avatarInst_s* avatar, float level, uint32_t fromCan, uint32_t fromRain, uint32_t key);
void bifWatermeterNetSyncHandleWaterLevel(avatar::avatarInst_s* avatar, const platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::bif

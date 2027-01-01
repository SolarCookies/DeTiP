#pragma once

// generator2, native: a sighting's award sent to the session and a received one handled (wave 4; stage 1
// generator2_generator.cpp). The signatures are the ones generator2_pending.h and game_event_send_pending.h declare.

#include <cstdint>

#include "game/avatar/avatar_types.h"

namespace detip::native::live {

struct liveMsg_s;

// The live message data buffer let go (inlined by the original). (As in pinataactor_pending.h.)
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::support {

// supportPinataMsg_Send_IncDecAutoPlayerStat(stat, tag, increment) (sub_8258AD48), native in game/support; copied here
// because support_pinata_msg.h clashes with generator2's headers.
void supportPinataMsg_Send_IncDecAutoPlayerStat(uint32_t stat, int32_t tag, int32_t increment);

}  // namespace detip::native::support

namespace detip::native::generator2 {

void meGenerator2GeneratorCheckSightingAwardSet(avatar::avatarInst_s* avatar, int32_t tag, uint32_t hadIt, int32_t exists);
uint32_t generator2GeneratorHandleRemoteSighting(live::liveMsg_s* msg, uint32_t size);

}  // namespace detip::native::generator2

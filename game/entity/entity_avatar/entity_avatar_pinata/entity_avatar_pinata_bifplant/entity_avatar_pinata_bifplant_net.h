#pragma once

// entity_avatar_pinata_bifplant_net, native: the live message steps the plant's net messages repeat: a data buffer,
// the game id packed first, the send to every connected member of the running session, the buffer let go. It brings in
// game/avatar/avatar_pending.h (through entity_avatar_pending.h), so the files that read the scene's structures do not
// include it (the two disagree on the scene's stand ins).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::entity::bifplant {

using platform::online::netPackInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// The game id of an avatar packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0u, 1u);
}

using live::SendToSessionMembers;
// The bits a pack instance's first entry takes.
inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

}  // namespace detip::native::entity::bifplant

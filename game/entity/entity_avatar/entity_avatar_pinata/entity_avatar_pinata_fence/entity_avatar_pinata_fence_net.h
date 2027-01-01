#pragma once

// entity_avatar_pinata_fence_net, native: the live message steps the fence's and the paving's net messages repeat
// (stage 1 pinataactor_support.h's helpers): a data buffer, the game id packed first, the send to every connected
// member of the running session or to its host alone, the buffer let go. It brings in game/avatar/avatar_pending.h
// (through entity_avatar_pending.h), so only the net sync files include it.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_pending.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::entity::fence_net {

using platform::online::netPackInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

// The channel most pinata messages go on.
inline constexpr uint32_t kChannel = 6;

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// The game id of an avatar packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, avatar::avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0u, 1u);
}

// The bits a pack instance takes, and its first entry.
inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

// A flag written with the pinata workspace's bool pack (+80) at a bit of the buffer.
inline void PackFlag(uint8_t* buffer, uint32_t value, uint32_t bit) {
  const uint32_t local = value;
  platform::online::netPackInstCompressTo(platform::online::netPackGetFlagPack(), buffer, &local, 0u, bit);
}

// Whether the running session is in a state messages go out in (2 to 4).
inline platform::online::liveSessionInst_s* RunningSession() {
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  if (session == nullptr) {
    return nullptr;
  }
  const int32_t state = platform::online::liveSessionInstGetState(session);
  if (state != 2 && state != 4 && state != 3) {
    return nullptr;
  }
  return session;
}

using live::SendToSessionMembers;
using live::SendToHost;

}  // namespace detip::native::entity::fence_net

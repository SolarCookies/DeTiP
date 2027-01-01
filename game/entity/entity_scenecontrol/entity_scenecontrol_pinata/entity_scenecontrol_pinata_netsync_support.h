#pragma once

// entity scenecontrol pinata net sync, native: what the fight's and the mate controller's live messages inline (stage 1
// pinataactor_support.h): the data buffers, a received message unpacked, the session sends to every member, to one box
// or to the host, and a flag packed through the pinata bool pack. In a namespace of their own, so they never meet the
// garden parts' send helpers (entity_scenecontrol_pinata_gardenparts_support.h) of the same names.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netsync_pending.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::entity::scenecontrol::netsync {

// The session key the pinata messages go out on, and their channels: 6 (ignore old, ack required) for most, 2 for the
// fight result and the trouble alert.
inline constexpr uint32_t kSessionKeyGame = 101;
inline constexpr uint32_t kChannelGame = 6;
inline constexpr uint32_t kChannelAlert = 2;

// The bits a game id takes in a message.
inline constexpr uint32_t kGameIdBits = 21;

// The pinata bool pack (g_netPackPinataWorkspace + 80).
inline constexpr uint32_t kPinataPackBool = 80;

inline net::netPackInst_s* BoolPack() {
  return net::netPackPinataGetPack(kPinataPackBool);
}

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// Whether a session is starting, running or ending (states 2, 3 and 4).
inline bool SessionRunning(const live::liveSessionInst_s* session) {
  const int32_t state = live::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

using live::SendToSessionMembers;

// The message sent to the box of session key `key` alone, while the game session is running and that member is
// connected; a key of -1 (as a signed byte) gets none.
inline void SendToBox(uint32_t key, uint32_t msgId, const uint8_t* buffer, uint32_t bits, uint32_t channel) {
  live::liveSessionInst_s* const session = live::liveSessionsGetGameSession();
  if (session == nullptr || !SessionRunning(session)) {
    return;
  }
  const int32_t member = static_cast<int8_t>(key);
  if (member == -1) {
    return;
  }
  live::liveSessionGroup_s* const members = live::liveSessionInstGetMembers(session);
  if (live::liveSessionGroupIsConnected(members, member) == 0) {
    return;
  }
  void* const address = live::liveSessionGroupGetAddress(members, key);
  if (address == nullptr) {
    return;
  }
  live::liveMsgsOutboxSendEx(0, kSessionKeyGame, 1, msgId, channel, nullptr, buffer, bits, address, 0, 1, 0, 0);
}

// The message sent to the running game session's host box (its group) alone.
inline void SendToHost(uint32_t msgId, const uint8_t* buffer, uint32_t bits, uint32_t channel) {
  live::liveSessionInst_s* const session = live::liveSessionsGetGameSession();
  if (session == nullptr || !SessionRunning(session)) {
    return;
  }
  live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, msgId, channel, nullptr, buffer, bits, 0);
}

// A flag packed as a bool (1 when set) at `bit` through the bool pack.
inline void PackFlag(uint8_t* buffer, uint32_t flag, uint32_t bit) {
  const uint32_t value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0, bit);
}

}  // namespace detip::native::entity::scenecontrol::netsync

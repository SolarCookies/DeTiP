#pragma once

// net, native: how the net syncs send and receive their live messages (stage 1 pinataactor_support.h and the crate's
// copies): a send buffer taken and let go, a received message unpacked into a receive buffer, and a message sent to
// every connected member of the running session, to the session as a group, or to its host alone.

#include <cstdint>

#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/net/net_live_pending.h"

namespace detip::native::net {

// The running session is in one of its playing states (2, 3 and 4).
inline bool SessionRunning(const platform::online::liveSessionInst_s* session) {
  if (session == nullptr) {
    return false;
  }
  const int32_t state = platform::online::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;
using live::SendToSessionMembers;

// The message sent to the current session as a group (liveSessionSendMessage: group 2, every member, channel 6).
inline void SendToSession(uint32_t messageId, const uint8_t* buffer, uint32_t bits) {
  platform::online::liveSessionSendMessage(0u, 2u, 0xFFFFFFFFu, 1u, messageId, 6u, 0u, buffer, bits);
}

using live::SendToHost;

}  // namespace detip::native::net

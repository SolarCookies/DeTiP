#pragma once

// entity scenecontrol pinata garden parts, native: the live message sends the status bar's store net sync and the
// weather controller inline: to every connected member of the game's session, or to one box.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::entity::scenecontrol {

// The session key and channel the controllers' live messages go out on.
inline constexpr uint32_t kLiveSessionKeyGame = 101;
inline constexpr uint32_t kLiveChannelGame = 6;

// Whether a session has started (states 2, 3 and 4).
inline bool SessionStarted(const live::liveSessionInst_s* session) {
  const int32_t state = live::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

using live::SendToSessionMembers;

// A message to the box of `box` alone while the game's session has started and the box is connected; a box of -1 gets
// none.
inline void SendToBox(uint8_t box, uint32_t messageId, const void* buffer, uint32_t bits) {
  live::liveSessionInst_s* const session = live::liveSessionsGetGameSession();
  if (session == nullptr || !SessionStarted(session)) {
    return;
  }
  const int32_t index = static_cast<int8_t>(box);
  if (index == -1) {
    return;
  }
  live::liveSessionGroup_s* const members = live::liveSessionInstGetMembers(session);
  if (live::liveSessionGroupIsConnected(members, index) == 0) {
    return;
  }
  void* const address = live::liveSessionGroupGetAddress(members, box);
  if (address == nullptr) {
    return;
  }
  live::liveMsgsOutboxSendEx(0, kLiveSessionKeyGame, 1, messageId, kLiveChannelGame, nullptr, buffer, bits, address, 0, 1, 0, 0);
}

}  // namespace detip::native::entity::scenecontrol

#include "game/live/live_session/live_session_send.h"

#include "game/live/live.h"
#include "game/live/live_session_keys.h"
#include "game/live/live_types.h"

namespace detip::native::live {

bool IsClient() {
  return liveSessionInstIsClient(0) != 0;
}

bool IsHosting() {
  return liveSessionInstIsHosting(0) != 0;
}

liveSessionInst_s* liveSessionsGetSending() {
  liveSessionInst_s* const session = liveSessionGetWorkspace()->instances[0];
  if (session == nullptr) {
    return nullptr;
  }
  const int32_t state = session->mode;
  return state >= 2 && state <= 4 ? session : nullptr;
}

void SendToSessionMembers(uint32_t messageId, const void* buffer, uint32_t bits, uint32_t properties) {
  liveSessionInst_s* const session = liveSessionsGetSending();
  if (session == nullptr) {
    return;
  }
  liveSessionGroup_s& group = session->group;
  const int32_t count = static_cast<int32_t>(group.uniqueRemoteCount);
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t member = static_cast<uint8_t>(group.uniqueRemoteKeys[i]);
    const liveSessionUser_s* const user = group.slots[static_cast<int8_t>(member)].member;
    if (user == nullptr || (user->properties & 1u) == 0) {
      continue;
    }
    const liveNetworkAddress_s* const address = liveSessionGroupGetAddress(&group, member);
    if (address != nullptr) {
      liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, 1, messageId, properties, nullptr, static_cast<const uint8_t*>(buffer), bits, address, 0, 1, 0, 0);
    }
  }
}

void SendToHost(uint32_t messageId, const void* buffer, uint32_t bits, uint32_t properties) {
  liveSessionInst_s* const session = liveSessionsGetSending();
  if (session == nullptr) {
    return;
  }
  meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, &session->hostAddress, 1, messageId, properties, nullptr, static_cast<const uint8_t*>(buffer), bits, 0);
}

}  // namespace detip::native::live

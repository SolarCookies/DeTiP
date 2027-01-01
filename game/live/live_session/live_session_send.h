#pragma once

// live_session_send, native: which side of the session this box is on, and a message to everyone in the session or to
// its host, which the original has written out in every module that sends one.

#include <cstdint>

namespace detip::native::live {

struct liveSessionInst_s;

// How most pinata messages go out.
inline constexpr uint32_t kSendPropertiesDefault = 6;

// Whether this box joined another's session, and whether it hosts one.
bool IsClient();
bool IsHosting();

// Session 0 while it is starting, running or ending, the states messages go out in; null otherwise.
liveSessionInst_s* liveSessionsGetSending();

// The message sent to each connected member of that session, one by one.
void SendToSessionMembers(uint32_t messageId, const void* buffer, uint32_t bits, uint32_t properties = kSendPropertiesDefault);

// The message sent to the box that hosts that session.
void SendToHost(uint32_t messageId, const void* buffer, uint32_t bits, uint32_t properties = kSendPropertiesDefault);

}  // namespace detip::native::live

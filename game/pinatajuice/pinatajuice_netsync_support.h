#pragma once

// pinatajuice net sync, native: the steps the juice, pinata avatar and diggable surface net syncs repeat (stage 1
// game/pinataactor/pinataactor_support.h and pinatajuice_curdig.h), on the native live module: a message data buffer
// taken and let go, a received message unpacked, a message sent to the members of a session, to the session as a
// group or to its host. (The pack steps they share are in pinatajuice_netsync.h.)
//
// The pinata actor's net sync files cannot include game/live (their pending headers declare the live calls
// differently); they send through game/net/net_msg_support.h instead.

#include <cstdint>

#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_support.h"
#include "game/pinatajuice/pinatajuice_netsync.h"

namespace detip::native::live {

struct liveMsg_s;  // a received live message: the message bytes the handler unpacks from

}  // namespace detip::native::live

namespace detip::native::pinatajuice::netsync {

// The message properties the pinata messages are sent with (the outbox's properties word, 6 on the guest).
inline constexpr uint32_t kSendProperties = 6;

using live::GetDataBuffer;

// The message buffer let go (inlined by the original: its use count lowered).
inline void ReleaseDataBuffer(uint8_t* buffer) {
  live::ReleaseDataBuffer(buffer);
}

// The live message `msg` unpacked from `offset` into a receive buffer, which is returned.
inline uint8_t* UnpackLiveMsg(const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = GetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), nullptr, buffer, nullptr, offset);
  return buffer;
}

// The message sent to each member in use of a session in the lobby, activating or active (the outbox send to each
// member's address the original inlines).
inline void SendToMembersOf(live::liveSessionInst_s* inst, uint32_t messageId, const uint8_t* buffer, uint32_t bits, uint32_t properties = kSendProperties) {
  if (inst == nullptr || !live::IsConnected(inst)) {
    return;
  }
  live::SendToMembers(inst, messageId, properties, nullptr, buffer, bits);
}

// The running session (session key 0, g_liveSessions +20 on the guest), which most pinata messages go to.
inline live::liveSessionInst_s* RunningSession() {
  return live::liveSessionGetWorkspace()->instances[0];
}

// The current session (g_liveSessions +28), which the juice's owner, opponent, property and extra value messages go
// to.
inline live::liveSessionInst_s* CurrentSession() {
  return live::liveSessionGetWorkspace()->current;
}

inline void SendToSessionMembers(uint32_t messageId, const uint8_t* buffer, uint32_t bits, uint32_t properties = kSendProperties) {
  SendToMembersOf(RunningSession(), messageId, buffer, bits, properties);
}

// The message sent to the running session's host box alone.
inline void SendToHost(uint32_t messageId, const uint8_t* buffer, uint32_t bits, uint32_t properties) {
  live::liveSessionInst_s* inst = RunningSession();
  if (inst == nullptr || !live::IsConnected(inst)) {
    return;
  }
  live::meLiveSessionGroupSendToSingleBox(inst, 0xFFFFFFFFu, &inst->hostAddress, 1u, messageId, properties, nullptr, buffer, bits, 0u);
}

// The message sent to session 0 as a group (liveSessionSendMessage: every member).
inline void SendToSession(uint32_t messageId, const uint8_t* buffer, uint32_t bits) {
  live::liveSessionSendMessage(0u, 2u, 0xFFFFFFFFu, 1u, messageId, kSendProperties, nullptr, buffer, bits);
}

// Whether this box may tell the others a pinata's interaction possible flag: no running session, an inactive one, or
// one it hosts.
inline bool SessionLetsSend() {
  const live::liveSessionInst_s* inst = RunningSession();
  return inst == nullptr || inst->mode == 0 || inst->hosting != 0;
}

}  // namespace detip::native::pinatajuice::netsync

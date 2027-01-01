#pragma once

// traps_manager_net, native: what the traps' network messages share (stage 1 game/traps_manager_net.h). A client sends
// the host its trap requests (377 place, 379 bait, 380 bait removed, 381 a catch) and the host answers (378) and sends
// the trap list (382). Each message is packed into a live message buffer through the pinata packs.

#include <cstdint>

#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "game/traps_manager/traps_manager_pending.h"

namespace detip::native::traps::net {

// The pinata packs the traps use (offsets into the pinata pack workspace): a flag, a tag and the trap count.
inline constexpr uint32_t kPackFlag = 80;
inline constexpr uint32_t kPackTag = 272;
inline constexpr uint32_t kPackCount = 464;

// The bits of a position's x and z packed whole.
inline constexpr uint32_t kPositionBits = 64;

inline constexpr uint32_t kMsgPlaceTraps = 377;
inline constexpr uint32_t kMsgReply = 378;
inline constexpr uint32_t kMsgBaitTraps = 379;
inline constexpr uint32_t kMsgBaitRemoved = 380;
inline constexpr uint32_t kMsgTrapCatch = 381;
inline constexpr uint32_t kMsgTrapList = 382;
inline constexpr uint32_t kMsgChannel = 6;

// The one scene id a trap message tells apart (as a flag), and the main garden's.
inline constexpr int32_t kSceneIdNeighbour = 33;
inline constexpr int32_t kSceneIdMainGarden = 34;

inline native::net::netPackInst_s* Pack(uint32_t offset) {
  return native::net::netPackPinataGetPack(offset);
}

// The bits a pack's first entry writes, and the bits of the count pack.
inline uint32_t PackBits(uint32_t offset) {
  return native::net::netPackInstGetEntryBits(Pack(offset), 0);
}

inline uint32_t CountBits() {
  return native::net::netPackInstGetSizeInBits(Pack(kPackCount));
}

// The pack of a position's x and z sent whole (the first position type's), and the rotation pack.
inline native::net::netPackInst_s* PositionPack() {
  return &ml::mlNetPosGetData()->types[0].posFullXZ;
}

inline native::net::netPackInst_s* RotationPack() {
  return ml::mlNetRotGetPack();
}

inline void CompressTo(native::net::netPackInst_s* pack, uint8_t* buffer, const void* values, uint32_t index, uint32_t bits) {
  native::net::netPackInstCompressTo(pack, buffer, values, index, bits);
}

inline void CompressFrom(native::net::netPackInst_s* pack, const uint8_t* buffer, void* values, uint32_t index, uint32_t bits) {
  native::net::netPackInstCompressFrom(pack, buffer, values, index, bits);
}

// A live message's data buffer for a message being sent, zeroed first, or for one being read.
inline uint8_t* OutgoingBuffer() {
  return static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
}

inline uint8_t* IncomingBuffer(const uint8_t* msg, uint32_t size) {
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, nullptr, size);
  return buffer;
}

using live::ReleaseDataBuffer;

// A message of `bits` bits in the buffer sent to the current session's host, while the session takes messages (modes
// 2, 3 and 4). What the original leaves in r3: the send's result, or the session's low word when none is sent.
inline uint32_t SendToHost(uint8_t* buffer, uint32_t bits, uint32_t msgId) {
  live::liveSessionInst_s* const session = live::liveSessionsGetCurrent();
  if (session == nullptr) {
    return 0;
  }
  const int32_t mode = live::liveSessionInstGetMode(session);
  if (mode != 2 && mode != 4 && mode != 3) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(session));
  }
  return live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, msgId, kMsgChannel, nullptr, buffer, bits, 0);
}

}  // namespace detip::native::traps::net

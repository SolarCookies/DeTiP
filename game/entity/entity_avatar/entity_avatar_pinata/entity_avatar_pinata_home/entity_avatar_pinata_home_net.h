#pragma once

// entity_avatar_pinata_home_net, native: the live message steps the home's net messages repeat (as the plant's,
// entity_avatar_pinata_bifplant_net.h): a data buffer, the game id packed first, the send to every connected member of
// the running session, to one member or to the host, the buffer let go; and the packs the home packs with. It brings
// in game/avatar/avatar_pending.h (through entity_avatar_pending.h), so only the net sync files include it.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_support.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/net/net_pack.h"

namespace detip::native::platform::online {

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_8223A0F0): where a member's box is. Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// The running session's host box (its address at +116), and meLiveSessionGroupSendToSingleBox(session, a, address, b,
// msgId, channel, c, buffer, bits, d) (sub_822342A0): a message sent to one box. (entity_scenecontrol_pinata_gardenparts
// declares it in live with the same parameters.)
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);

// The pinata net workspace's packs the home reads inline: the home's version 1 create pack (0x83DBD8F0, its mode and
// its desired mode) and the pack of a mode, an index or a small count (0x83DBD910); and the live messages' session key
// pack (the outbox buffers' list at 0x83D3C88C, +908).
netPackInst_s* netPackPinataHomeGetDOV1Pack();
netPackInst_s* netPackPinataGetSmallPack();
netPackInst_s* liveMsgsGetSessionKeyPack();

}  // namespace detip::native::platform::online

namespace detip::native::entity::home {

using platform::online::netPackInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0), and the bits every create message starts
// with.
inline constexpr uint32_t kGameIdBits = 21;
inline constexpr uint32_t kCreateHeaderBits = 105;

// The pinata pack workspace's packs the home's messages use (netPackPinataGetPack): the resident count (+480), the part
// count (+640) and a part (+656).
inline constexpr uint32_t kPackResidentCount = 480;
inline constexpr uint32_t kPackPartCount = 640;
inline constexpr uint32_t kPackPart = 656;

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// The bits a pack instance takes, and those of its first entry.
inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

// A pack written from `data` at *offset of the stream and the offset moved past it; the same read back.
inline void PackAt(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t* offset) {
  platform::online::netPackInstCompressTo(pack, buffer, data, 0u, *offset);
  *offset += PackBits(pack);
}

inline void UnpackAt(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t* offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, data, 0u, *offset);
  *offset += PackBits(pack);
}

// A game id packed at `offset` (21 bits) and read back.
inline void PackId(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t offset) {
  net::netPackCommonAvatarTo(buffer, id, offset, 1u);
}

inline void UnpackId(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t offset) {
  net::netPackCommonAvatarFrom(buffer, id, offset, 1u);
}

// The game id of an avatar packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, const avatarInst_s* avatar) {
  PackId(buffer, GameId(avatar), 0u);
}

// The flag most messages send through the flag pack.
inline void PackFlag(uint8_t* buffer, uint32_t value, uint32_t offset) {
  const uint32_t local = value;
  platform::online::netPackInstCompressTo(platform::online::netPackGetFlagPack(), buffer, &local, 0u, offset);
}

// A flag read from a received buffer: the bits it took.
inline uint32_t UnpackBool(const uint8_t* buffer, uint32_t* result, uint32_t offset) {
  return net::netPackPinataCompressBoolFrom(buffer, result, offset);
}

// gameIdFindOwner(id, 1, 1), as every handler calls it.
inline avatarInst_s* FindOwner(const obj::gameIdComplete_s* id) {
  return game::gameIdFindOwner(id, 1u, 1u);
}

// The running session (key 0), when it is in states 2 to 4; null otherwise.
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

// Whether a session member's box is connected (its user's flags bit 0).
inline bool MemberConnected(platform::online::liveSessionMember_s* members, int32_t member) {
  platform::online::liveSessionUser_s* user = platform::online::liveSessionMemberGetUser(members, member);
  return user != nullptr && (*platform::online::liveSessionUserGetFlags(user) & 1u) != 0;
}

using live::SendToSessionMembers;

// The message sent to the one member of the running session whose key is `key` (-1 for none), on channel 2, when it
// is connected.
inline void SendToMember(uint32_t key, uint32_t messageId, const uint8_t* buffer, uint32_t bits) {
  platform::online::liveSessionInst_s* session = RunningSession();
  if (session == nullptr) {
    return;
  }
  const int32_t member = static_cast<int8_t>(key);
  if (member == -1) {
    return;
  }
  platform::online::liveSessionMember_s* members = platform::online::liveSessionInstGetMembers(session);
  if (!MemberConnected(members, member)) {
    return;
  }
  platform::online::liveMsgAddress_s* address = platform::online::liveSessionGroupGetAddress(members, static_cast<uint8_t>(key & 0xFFu));
  if (address == nullptr) {
    return;
  }
  platform::online::liveMsgsOutboxSendEx(0u, 101u, 1u, messageId, 2u, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
}

using live::SendToHost;

}  // namespace detip::native::entity::home

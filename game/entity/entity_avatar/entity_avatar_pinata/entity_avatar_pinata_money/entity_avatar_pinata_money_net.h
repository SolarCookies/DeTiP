#pragma once

// entity_avatar_pinata_money_net, native: the live message steps the coin's net messages repeat (as the plant's and the
// home's): a data buffer, the game id packed first, the send to every connected member of the running session or to
// its host, the buffer let go; and the packs the coin packs with. It brings in entity_avatar_pending.h, so only the net
// sync file includes it.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_pending.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As in
// entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::net {

// netPackPinataCompressAvatarMoveVecTo(buffer, move, bit) and ...From (stage 1 game/net): an avatar's velocity; the bits
// written or read. (As in support_pinata_sweet_pending.h.)
uint32_t netPackPinataCompressAvatarMoveVecTo(uint8_t* buffer, const ml::mlVec* move, uint32_t bit);
uint32_t netPackPinataCompressAvatarMoveVecFrom(const uint8_t* buffer, ml::mlVec* move, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::platform::online {

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_8223A0F0): where a member's box is. Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// The running session's host box (its address at +116), and meLiveSessionGroupSendToSingleBox(session, a, address, b,
// msgId, channel, c, buffer, bits, d) (sub_822342A0): a message sent to one box. (As in
// entity_avatar_pinata_home_net.h.)
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);

// The live messages' session key pack (the outbox buffers' list at 0x83D3C88C, +908). (As in
// entity_avatar_pinata_home_net.h.)
netPackInst_s* liveMsgsGetSessionKeyPack();

// The coin's create pack (0x83DBD944: its mode, whether it can be collected and whether it was credited).
netPackInst_s* netPackPinataMoneyGetCreatePack();

}  // namespace detip::native::platform::online

namespace detip::native::entity::money {

using platform::online::netPackInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

// The pinata pack workspace's move pack (+512), whose bits a flying coin's create counts.
inline netPackInst_s* MovePack() {
  return platform::online::netPackPinataGetPack(512);
}

inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// The game id of an avatar packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, avatar::avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0u, 1u);
}

// The running session, when it is in one of the states messages go out in (2 to 4).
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

}  // namespace detip::native::entity::money

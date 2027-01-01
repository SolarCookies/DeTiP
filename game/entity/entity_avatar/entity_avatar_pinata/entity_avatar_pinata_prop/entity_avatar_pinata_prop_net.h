#pragma once

// entity_avatar_pinata_prop_net, native: the live message steps the prop's net messages repeat (as the home's,
// entity_avatar_pinata_home_net.h): a data buffer, the game id packed first, the send to the session, to every
// connected member of it or to its host, the buffer let go; and the packs the prop packs with. It brings in
// game/avatar/avatar_pending.h (through entity_avatar_pending.h), so only the net sync file includes it.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_pending.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::live {

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
uint32_t liveUserGroupGetMember(uint32_t user);

}  // namespace detip::native::live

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

// liveSessionGroupSendMessage(session, a, b, c, msgId, channel, d, data, bits, e) (sub_82234160): a message sent to the
// session's members. (As in entity_avatar_pinata_crate_net.h.)
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t a, uint32_t b, uint32_t c, uint32_t msgId, uint32_t channel, uint32_t d, const void* data, uint32_t bits, uint32_t e);

// The live messages' session key pack (the outbox buffers' list at 0x83D3C88C, +908). (As in
// entity_avatar_pinata_home_net.h.)
netPackInst_s* liveMsgsGetSessionKeyPack();

// The pinata net workspace's packs of the prop: its create pack (0x83DBD9F4: its mode, its particles flag and whether
// it is the disco lamp) and the disco lamp's (0x83DBDA04: its sweep's flag, line and timer).
netPackInst_s* netPackPinataPropGetCreatePack();
netPackInst_s* netPackPinataPropGetLampPack();

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify(target, ability, state) (sub_82588BF8) and supportPinataTagIsTotemPiece(tag)
// (sub_825A1D70), native in support_pinata_msg.h, which cannot be included beside game/avatar/avatar_pending.h (it
// declares supportPinataMsg_Send_SetAnimDuration with another return type). Copied from support_pinata_msg.h.
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);
uint32_t supportPinataTagIsTotemPiece(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::ui {

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C), the pinata net workspace's user index at the same place.
// (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::entity::prop_net {

using platform::online::netPackInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

// The pinata pack workspace's amount pack (+432).
inline netPackInst_s* AmountPack() {
  return platform::online::netPackPinataGetPack(432u);
}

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

// An entry of a pack written or read at `offset`.
inline void CompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t offset) {
  platform::online::netPackInstCompressTo(pack, buffer, data, index, offset);
}

inline void CompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, data, index, offset);
}

// The game id of an avatar packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, avatar::avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0u, 1u);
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

using live::SendToSessionMembers;
using live::SendToHost;

}  // namespace detip::native::entity::prop_net

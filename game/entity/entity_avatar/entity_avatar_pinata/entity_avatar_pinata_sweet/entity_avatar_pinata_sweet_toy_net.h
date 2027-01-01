#pragma once

// entity_avatar_pinata_sweet_toy_net, native: what the toy's net sync file needs besides entity_avatar_pending.h (the
// net packs, live messages and game ids): the toy's packs, the live steps its messages repeat (a data buffer, the game
// id first, the send to every connected member of the running session, the buffer let go) and copies of the native
// support declarations it calls, since support_pinata_msg.h cannot sit beside entity_avatar_pending.h.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_toy.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_toy_pending.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/net/net_pack.h"

namespace detip::native::ml {

// mlNetPosXZCompressTo(buffer, pos, bit, scene, full) (sub_822489B0) and ...From (sub_82248AA8): a position's x and z;
// the bits written or read. (As in support_pinata_avatar_pending.h.)
uint32_t mlNetPosXZCompressTo(uint8_t* buffer, const mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);
uint32_t mlNetPosXZCompressFrom(const uint8_t* buffer, mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);

}  // namespace detip::native::ml

namespace detip::native::platform::online {

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_8223A0F0): where a member's box is. Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// liveSessionGroupSendMessage(session, a, b, c, msgId, channel, d, data, bits, e) (sub_82234160): a message sent to the
// session's members. (As in entity_avatar_pinata_crate_net.h.)
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t a, uint32_t b, uint32_t c, uint32_t msgId, uint32_t channel, uint32_t d, const void* data, uint32_t bits, uint32_t e);

// The toy's packs: its kind's (g_entityAvatarPinataToyPack, 0x83DBDA94: the mode), its lamps' (0x83DBDAA4: the
// parts' six entries) and the parts' yaw pack (0x83D3CAC4, its bits at +8 of it; the instance before it at 0x83D3CAB4).
netPackInst_s* netPackPinataToyGetKindPack();
netPackInst_s* netPackPinataToyGetLampPack();
netPackInst_s* netPackGetToyYawPack();

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataTagGetNumberOfLamps(tag) (sub_825A1DE0), copied from the native support_pinata_msg.h.
uint32_t supportPinataTagGetNumberOfLamps(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::entity::toy {

using platform::online::netPackInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

// The pinata pack workspace's packs the toy uses: the flag pack (+80) and the parts message's toy count (+480).
inline netPackInst_s* FlagPack() {
  return platform::online::netPackGetFlagPack();
}

inline netPackInst_s* CountPack() {
  return platform::online::netPackPinataGetPack(480);
}

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// A game id packed at `offset` and read back; an avatar's at bit 0.
inline void PackId(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t offset) {
  net::netPackCommonAvatarTo(buffer, id, offset, 1u);
}

inline void UnpackId(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t offset) {
  net::netPackCommonAvatarFrom(buffer, id, offset, 1u);
}

inline void PackGameId(uint8_t* buffer, avatar::avatarInst_s* avatar) {
  PackId(buffer, &avatar->objectInstance._id.complete, 0u);
}

// gameIdFindOwner(id, 1, 1), as every handler calls it.
inline avatar::avatarInst_s* FindOwner(const obj::gameIdComplete_s* id) {
  return game::gameIdFindOwner(id, 1u, 1u);
}

// A flag written through the flag pack at `offset`, and one read: the bits it took.
inline void PackFlag(uint8_t* buffer, uint32_t value, uint32_t offset) {
  const uint32_t local = value;
  platform::online::netPackInstCompressTo(FlagPack(), buffer, &local, 0u, offset);
}

inline uint32_t UnpackBool(const uint8_t* buffer, uint32_t* result, uint32_t offset) {
  return net::netPackPinataCompressBoolFrom(buffer, result, offset);
}

using live::SendToSessionMembers;

}  // namespace detip::native::entity::toy

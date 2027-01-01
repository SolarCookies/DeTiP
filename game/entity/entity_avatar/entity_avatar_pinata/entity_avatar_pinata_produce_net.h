#pragma once

// entity_avatar_pinata_produce_net, native: the live message steps the produce classes' net messages repeat (the seed,
// the seed hole, the bud, the fruit, the vegetable, the produce and the flower head): a data buffer, the game id packed
// first, the send to every connected member of the running session, the buffer let go. Stage 1 keeps these in the
// shared entity_avatar_support.h; the native entity_avatar_support.h does not have them yet, and the plant's own copy
// (entity_avatar_pinata_bifplant_net.h) brings in the plant's pending header, whose stand ins clash with the support
// module's headers, so the produce classes share this one until the shared header takes it.
//
// It brings in game/avatar/avatar_pending.h (through entity_avatar_pending.h), so a file that reads the scene's
// structures does not include it.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::platform::online {

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_8223A0F0): where a member's box is. Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

}  // namespace detip::native::platform::online

namespace detip::native::entity::produce_net {

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// The game id of an avatar packed at bit `bit` of a send buffer (global, as every produce message packs it); the bits
// written.
inline uint32_t PackGameId(uint8_t* buffer, avatar::avatarInst_s* avatar, uint32_t bit = 0) {
  return net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, bit, 1u);
}

using live::SendToSessionMembers;

// The bits a pack instance takes, and those of one of its entries.
inline uint32_t PackBits(const platform::online::netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t EntryBits(const platform::online::netPackInst_s* pack, uint32_t index) {
  return pack->firstEntry.get()[index].sizeInBits;
}

}  // namespace detip::native::entity::produce_net

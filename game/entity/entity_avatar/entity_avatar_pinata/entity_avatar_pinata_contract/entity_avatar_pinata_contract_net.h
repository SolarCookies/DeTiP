#pragma once

// entity_avatar_pinata_contract_net, native: what the contract's net sync file sends its collect message with: a data
// buffer, the game id packed first, the send to every connected member of the running session, the buffer let go. The
// live and net pack declarations it needs are repeated word for word from game/avatar/avatar_pending.h and
// entity_avatar_pinata_bifplant_pending.h, which this file cannot include beside the race's headers (they declare the
// live functions under other types).

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/live/live_session/live_session_send.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

}  // namespace detip::native::live

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveMsgAddress_s;      // where a live message came from
struct liveSessionInst_s;     // a live session
struct liveSessionMember_s;   // a session's member table
struct liveSessionUser_s;     // a session user

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). Read
// inline. (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);

// A session's state at +12 (0 idle) and its member table at +176 (68 bytes a member, the member's user at +4). Read
// inline. (As in avatar_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);

// A session user's flags at +12 (bit 0 connected). Read and written inline. (As in avatar_pending.h.)
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_8223A0F0): where a member's box is. Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40): a live message's data buffer, its 1264 bytes zeroed first when
// clear is 1. meLiveMsgsInstReleaseDataBuffer(buffer), inlined. (As in avatar_pending.h.)
using live::meLiveMsgsInstReleaseDataBuffer;

// liveMsgsOutboxSendEx(a, key, b, msgId, properties, data, extra, extraBits, address, c, d, e, f) (sub_82230E28): a
// message sent on the key's session, its fixed data and extraBits of extra. (As in avatar_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

}  // namespace detip::native::platform::online

namespace detip::native::entity::contract {

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

using live::SendToSessionMembers;

}  // namespace detip::native::entity::contract

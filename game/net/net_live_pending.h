#pragma once


// net, native: the live sessions and messages the net syncs send and receive through, declared in platform::online as
// the crate's entity_avatar_pinata_crate_net.h and cursor_netsync_pending.h have them, word for word (the online
// conversion owns them). This header must not be included beside a header that defines platform::online's own
// netPackInst_s; it declares none of the net packs.

#include <cstdint>

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveSessionInst_s;       // a live session
struct liveSessionMember_s;     // a session's member table
struct liveSessionUser_s;       // a session user (a message's sender)
struct liveMsg_s;               // a received live message
struct liveMsgAddress_s;        // where a live message came from
struct liveMsgsInboxHandler_s;  // a registered message handler

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). A
// session's state at +12 and its member table at +176 (68 bytes a member, the member's user at +4); a user's flags at
// +12 (bit 0 connected); the member count (+460) and the member numbers (+468). Read inline.
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);

// liveSessionGroupGetAddress(members, member) (sub_82235540): where a member's box is.
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// The live message buffers, unpacking and sends: meLiveMsgsInstGetDataBuffer (sub_8222ED40) and the release it inlines,
// liveMsgsInstUnpackUsingStaticBufferForEx (sub_822308F0), liveMsgsOutboxSendEx (sub_82230E28), a session's host
// address (+116) with meLiveSessionGroupSendToSingleBox (sub_822342A0), and liveSessionGroupSendMessage (sub_82234160).
using live::meLiveMsgsInstReleaseDataBuffer;
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
const liveMsgAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);

// liveSessionSendMessage(a, group, target, b, id, kind, c, buffer, size) (sub_822340F8): a message sent to the session.
// (As in cursor_marker_netsync_pending.h.)
void liveSessionSendMessage(uint32_t a, uint32_t group, uint32_t target, uint32_t b, uint32_t id, uint32_t kind, uint32_t c, const void* buffer, uint32_t size);

}  // namespace detip::native::platform::online

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session): nonzero when this box joined
// another's session, or hosts one. (As in most pending headers, in namespace live.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

}  // namespace detip::native::live

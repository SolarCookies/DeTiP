#pragma once

// entity body pinata net sync, native: what the pinata body's net sync files (the animal's feelings messages and the
// path message) call that is not native yet. Declared only, each with its stage 1 symbol; declarations other pending
// headers already have are repeated word for word.
//
// The pack instances these messages use are set up by the game's live module (gameLiveMainInit, 824CC4A0), so they
// are reached through accessors under net, as entity_state's and pinataactor's are; the live sessions, the data
// buffers and the outbox are Xbox Live services and go under platform::online (as in game/avatar/avatar_pending.h). A
// received message keeps the live::liveMsg_s type its caller, pinataactor's message handler, passes.

#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::live {

struct liveMsg_s;      // a received live message
struct netPackInst_s;  // a net pack instance

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0): a received message's
// data unpacked. (As in pinataactor_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8) and netPackCommonAvatarFrom(buffer, id, bit,
// a) (sub_822228D0): an object's game id written or read; the bits. (As in entity_state_pinata_anim2stand_pending.h.)
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, a, bitOffset) (sub_8224EAE0), and a pack's size in bits (its word at +8). (As in
// entity_state_pinata_anim2stand_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);

// The pinata net workspace's feelings pack (0x83DBDB88: a feeling's number), as in pinataactor_pending.h, and the
// feeling's time pack after it (0x83DBDB98).
live::netPackInst_s* netPackGetPinataFeelingsPack();
live::netPackInst_s* netPackGetPinataFeelingTimePack();

// The pinata body's path message packs (0x83A58820: whether the path details follow; 0x83A58830: the details, five
// entries).
live::netPackInst_s* netPackGetEntityBodyPathPack();
live::netPackInst_s* netPackGetEntityBodyPathDetailsPack();

}  // namespace detip::native::net

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveSessionInst_s;    // a live session
struct liveSessionMember_s;  // a session's member table
struct liveSessionUser_s;    // a session user
struct liveMsgAddress_s;     // where a live message goes

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own), a
// session's state (+12) and member table (+176), a member's user and a user's flags (bit 0 connected). (As in
// game/avatar/avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);

// A session's member count (+460) and the member keys after it (+468, a byte each), and
// liveSessionGroupGetAddress(members, member) (sub_82235540): a member's address, null for none. (As in
// entity_avatar_pinata_crate_net.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and the buffer let go (inlined). (As in
// game/avatar/avatar_pending.h.)
using live::meLiveMsgsInstReleaseDataBuffer;

// liveMsgsOutboxSendEx(a, key, b, msgId, properties, data, extra, extraBits, address, c, d, e, f) (sub_82230E28). (As in
// game/avatar/avatar_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

}  // namespace detip::native::platform::online

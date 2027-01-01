#pragma once

// entity_avatar_pinata_crate_net, native: what the crate's net sync files share: the net packing and live session calls
// they make that game/avatar/avatar_pending.h (through entity_avatar_pending.h) does not declare, and the live message
// steps the crate's messages repeat (a data buffer, the game id packed first, the send to every member of the running
// session or to its host, the buffer let go). It does not include game/avatar/avatar_pending.h (through
// entity_avatar_pending.h), which clashes with the support labels' headers the create messages need; what the crate
// uses of it is repeated here word for word, as support_pinata_avatar_pending.h does.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "platform/platform_online_types.h"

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

struct liveSessionMember_s;   // a session's member table
struct liveSessionUser_s;     // a session user
struct liveMsg_s;             // a received live message
struct liveMsgAddress_s;      // where a live message came from

// The net packing and live message calls of avatar_pending.h the crate makes: netPackInstCompressTo and
// netPackInstCompressFrom (one entry of a pack at a bit offset), meNetPackSetValues and meNetPackRecalculateBitOffsets
// (a pack's set up), netPackPinataCompressBoolFrom, netPackCommonCompressSessionKeyFrom and netPackCommonAvatarTo, the
// session's member table, and the live message buffers, unpacking and outbox. (As in avatar_pending.h.)
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);
void meNetPackSetValues(netPackEntry_s* entry);
void meNetPackRecalculateBitOffsets(netPackInst_s* pack);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
using live::meLiveMsgsInstReleaseDataBuffer;
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// The pinata pack workspace (0x83DBE370, netPackInst_s of 16 bytes each, built by the pinata net code): the pack
// instance at byte `offset` into it. (As in entity_avatar_pending.h.)
netPackInst_s* netPackPinataGetPack(uint32_t offset);

// netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(buffer, obj, size, extraOffset, global) (sub_8224D6B8): an
// object's game id, the size of its update, its class and its params asset's hash packed at extraOffset; the bits.
uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(uint8_t* buffer, obj::objInst_s* obj, uint32_t size, uint32_t extraOffset, uint32_t global);

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_82235540; the bifplant header names sub_8223A0F0): where a member's
// box is. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// A session's host address (+116) and meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, c,
// buffer, bits, d) (sub_822342A0): a message sent to one box of the session. (As in support_pinata_avatar_pending.h.)
const liveMsgAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);

// liveSessionGroupSendMessage(session, a, b, c, msgId, channel, d, data, bits, e) (sub_82234160): a message sent to the
// session's group. (As in entity_strategy_pending_id01.h.)
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t a, uint32_t b, uint32_t c, uint32_t msgId, uint32_t channel, uint32_t d, const void* data, uint32_t bits, uint32_t e);

// The cursor member pack (0x83D3CC18): a session key byte. (entity_scenecontrol_pinata_store_pending.h declares it in
// namespace net.)
netPackInst_s* netPackGetCursorMemberPack();

// The crate's own pack entries, constant data of the original (netPackEntry_s, 52 bytes each): the create's 6
// (0x82BD83A0), and one each of the money (0x82BD7FBC), the items (0x82BD80F4), the flags (0x82BD822C) and the mode
// (0x82BD8304).
enum class netPackCrateEntries : uint32_t {
  kCreate,
  kMoney,
  kItems,
  kFlags,
  kMode,
};

netPackEntry_s* netPackGetCrateEntries(netPackCrateEntries table);

// The crate's pack instances the live main builds (gameLiveMain's pack tables, not native yet): version 1's create pack
// (0x83DBD720, 4 entries), version 2's (0x83DBD740, 10 entries), and the pair version 1's size reads (0x83DC1AF8 and
// the instance at 0x83DC1B08, whose bits it counts three times).
enum class netPackCratePacks : uint32_t {
  kDOV1Create,
  kDOV2Create,
  kDOV1Size,
  kDOV1SizeExtra,
};

netPackInst_s* netPackCrateGetPack(netPackCratePacks pack);

// The net pack common do packs (0x83D3CB48 on): the master's (0x83D3CB78, version 2's stored object header) and the
// slave's (0x83D3CB88, version 1's: the game id, the update's size, the class and the params asset's hash).
enum class netPackCommonDoPacks : uint32_t {
  kMaster,
  kSlave,
};

netPackInst_s* netPackCommonDoGetPack(netPackCommonDoPacks pack);

}  // namespace detip::native::platform::online

namespace detip::native::support {

// The support messages the net sync files send, native in game/support; declared as game/support/support_pinata_msg.h
// has them, since that header clashes with game/avatar/avatar_pending.h: supportPinataMsg_Send_AvatarUnmarked(avatar)
// and supportPinataMsg_BroadcastToScene_AvatarPacked(avatar, crate).
uint32_t supportPinataMsg_Send_AvatarUnmarked(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_BroadcastToScene_AvatarPacked(avatar::avatarInst_s* avatar, avatar::avatarInst_s* crate);

}  // namespace detip::native::support

namespace detip::native::entity::crate::net {

using platform::online::netPackInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

// The pinata pack workspace's packs the crate's messages use: the bool pack (+80), a tag (+272) and a 64 bit player id
// (+576).
inline netPackInst_s* BoolPack() {
  return platform::online::netPackPinataGetPack(80u);
}

inline netPackInst_s* TagPack() {
  return platform::online::netPackPinataGetPack(272u);
}

inline netPackInst_s* XuidPack() {
  return platform::online::netPackPinataGetPack(576u);
}

// The bits a pack instance takes, and the bits its first entry takes.
inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

// One entry of a pack written or read at a bit offset.
inline void CompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t offset) {
  platform::online::netPackInstCompressTo(pack, buffer, data, index, offset);
}

inline void CompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, data, index, offset);
}

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// The game id of an object packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, avatarInst_s* avatar) {
  native::net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0u, 1u);
}

// The box's own session (session 0) while it runs a game (states 2 to 4), null otherwise.
inline platform::online::liveSessionInst_s* RunningSession() {
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  if (session == nullptr) {
    return nullptr;
  }
  const int32_t state = platform::online::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3 ? session : nullptr;
}

using live::SendToSessionMembers;

// The message sent to the running session's host box alone, on channel 6. `leftover` is what the original leaves in
// the seventh argument's register (nothing the send reads for a message with data).
inline void SendToHost(uint32_t messageId, const uint8_t* buffer, uint32_t bits, const void* leftover) {
  platform::online::liveSessionInst_s* session = RunningSession();
  if (session == nullptr) {
    return;
  }
  platform::online::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, platform::online::liveSessionInstGetHostAddress(session), 1u, messageId, 6u, leftover, buffer, bits, 0u);
}

// A live message sent to the box's session: from the host to everyone (flags 2), from a client to the host (0). Returns
// the send's result.
inline uint32_t SendToSession(uint32_t messageId, const uint8_t* buffer, uint32_t bits) {
  const uint32_t flags = IsClient() ? 0u : 2u;
  return platform::online::liveSessionGroupSendMessage(platform::online::liveSessionsGetByKey(0u), flags, 0xFFFFFFFFu, 1u, messageId, 6u, 0u, buffer, bits, 0u);
}

}  // namespace detip::native::entity::crate::net

#pragma once

// entity scenecontrol pinata net sync, native: the live session and net pack functions the fight's and the mate
// controller's live messages call (stage 1 game/live and game/net), not native yet. Declared only, with the guest
// symbol each stands for. Every declaration that another pending header of this folder already has is repeated word
// for word (entity_scenecontrol_pinata_gardenparts_pending.h, entity_scenecontrol_misc_pending.h); the few new ones
// say so. Fields the original reads inline (the session's members, the net packs' sizes) are declared as accessors
// with the offset or address the original uses.
//
// The brief puts Xbox Live services under platform::online, as avatar_pending.h already declares the net packs and the
// live messages; this folder's pending headers use live:: and net::, so these follow them until consolidation picks
// one namespace.

#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::live {

struct liveMsg_s;             // a received live message (stage 1 game/live)
struct liveSessionInst_s;     // a live session
struct liveMsgAddress_s;      // a machine's address
struct liveSessionGroup_s;    // a session's group (its +116)
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address

// The game's session (the word at 0x82C4A4EC, g_liveSessions + 48), null for none, and a session's state (+12; 2, 3
// and 4 are the started states). Read inline. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
liveSessionInst_s* liveSessionsGetGameSession();
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

// A session's host address (+116), its members (+176), whether member `index` is connected (the member's +4
// connection, bit 0 of its +12), its member count (+460) and the member of each slot (the bytes from +468). Read
// inline. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionGroupIsConnected(const liveSessionGroup_s* group, int32_t member);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberOfSlot(const liveSessionInst_s* session, int32_t slot);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none. (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// meLiveSessionGroupSendToSingleBox(session, memberKey, address, a, msgId, properties, data, extra, extraBits, sendNow)
// (sub_822342A0). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t memberKey, void* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const void* extra, uint32_t extraBits, uint32_t sendNow);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28). (As
// in entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and meLiveMsgsInstReleaseDataBuffer(buffer) (inlined: the outbox
// buffer's use count at +1264 lowered). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0): a received message
// unpacked into the static data buffer. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::live

namespace detip::native::net {

struct netPackInst_s;  // a net pack: how a message's fields are packed into bits (stage 1 game/net)

// A pack's size in bits (+8), and the bits of its first entry (+4 of the entry its +4 points at). Read inline. (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack);
uint32_t netPackInstGetFirstEntryBits(const netPackInst_s* pack);

// netPackInstCompressTo(pack, buffer, data, index, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, index, bitOffset) (sub_8224EAE0). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
void netPackInstCompressTo(netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t bitOffset);
void netPackInstCompressFrom(netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t bitOffset);

// The pinata packs (g_netPackPinataWorkspace, 0x83DBE370), by their offset in it (the bool pack is +80). (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
netPackInst_s* netPackPinataGetPack(uint32_t offset);

// New: the fight's mode pack (0x83DBDBF8, one entry, set up by the live main's pack table), which carries the mode of
// the mode message (254) and the mode in the fight's create message. Read inline.
netPackInst_s* netPackGetFight2ModePack();

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8, the live messages' block at 0x83D3C88C + 300), whose
// first field is the message id. Read inline. (As in asset_pending.h, which declares it in live:: over live's own
// netPackInst_s.)
netPackInst_s* liveMsgsInstGetHeaderPack();

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8) and netPackCommonAvatarFrom(buffer, id,
// extraOffset, global): a game id; the bits written or read. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

// netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78): a flag read; the bits read. (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);

// netPackCommonCompressSessionKeyFrom(buffer, key, bit) (sub_8224E8C8) and netPackCommonCompressLocalSessionKeyTo(buffer,
// bit) (sub_8224E7C8): a session key read, or this box's written; the bits read or written. (As in
// entity_scenecontrol_pinata_gardenparts_pending.h and support_pinata_actor_pending.h.)
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);
uint32_t netPackCommonCompressLocalSessionKeyTo(uint8_t* buffer, uint32_t bit);

// netPackPinataCompressXUIDTo(buffer, xuid, bit) (as in support_pinata_world_pending.h) and, new,
// netPackPinataCompressXUIDFrom(buffer, xuid, bit): an eight byte value (an xuid, or an asset id read as one) written
// or read at bit; the bits it took.
uint32_t netPackPinataCompressXUIDTo(uint8_t* buffer, uint64_t xuid, uint32_t bit);
uint32_t netPackPinataCompressXUIDFrom(const uint8_t* buffer, uint64_t* xuid, uint32_t bit);

}  // namespace detip::native::net

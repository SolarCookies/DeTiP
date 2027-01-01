#pragma once

#include "game/net/net_pack.h"

// ui_game_shop, native: what the shops call that has no native version yet. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules go native. Signatures repeat the ones other pending headers
// already have, word for word.
//
// The net packs and the live sessions and messages are declared in platform::online, as the cursor's and the crate's
// pending headers have them. The net pack instance's layout is not repeated here: the two fields the shops read go
// through accessors.

#include <cstdint>

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
uint32_t liveSessionInstIsHosting(uint32_t sessionKey);
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::desc {

struct descList_s;  // a save's description, the list its components are added to (stage 1 game/desc)

}  // namespace detip::native::desc

namespace detip::native::player {

struct playerInst_s;  // a player (game/player)

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiGameShopUnlockableSaved_s;  // ui_game_shop_types.h

}  // namespace detip::native::ui

namespace detip::native::desc {

// descAddShopUnlockable(saved, a, desc) (sub_822EEEB8, the beta's name): an unlocked item added to the description as
// component 9 (version 20), its 40 bytes copied in. (The original's second argument is not read.)
void descAddShopUnlockable(const ui::uiGameShopUnlockableSaved_s* saved, uint32_t a, descList_s* desc);

// descComAdd(list, type, version) (sub_822EEFB0): a description component of the type added to the list; its data
// starts 68 bytes in. Null when it could not be made. (As in player_pending.h.)
uint8_t* descComAdd(descList_s* list, uint32_t type, uint32_t version);

}  // namespace detip::native::desc

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::entity {

// The plant's maturity (entityAvatarPinataBifPlantInst_s.maturity, +0x1098: 2 growing, 4 mature, 8 old). Read inline. (As in
// cursor_tool_bag_pending.h.)
int32_t entityAvatarPinataBifPlantGetMaturity(const avatar::avatarInst_s* plant);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0). (As in entity_body_pinata_animal_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in
// garden_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in cursor_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct netPackInst_s;       // a net pack instance (stage 1 game/ml/ml_net/ml_net.h)
struct liveSessionInst_s;   // a live session
struct liveSessionMember_s; // a session's member table
struct liveSessionUser_s;   // a session user
struct liveMsg_s;           // a received live message
struct liveMsgAddress_s;    // where a live message goes or came from

// netPackInstCompressTo(pack, buffer, data, index, extraOffset) (sub_8224E998) and netPackInstCompressFrom
// (sub_8224EAE0). (As in avatar_pending.h.)
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);

// The fields of a pack instance the shops read inline: its size in bits (+8) and the bits its first entry takes (its
// first netPackEntry_s's +4). Native only.
uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack);
uint32_t netPackInstGetFirstEntryBits(const netPackInst_s* pack);

// The pinata pack workspace (0x83DBE370, netPackInst_s of 16 bytes each): the pack instance at byte `offset` into it.
// (As in cursor_netsync_pending.h.)
netPackInst_s* netPackPinataGetPack(uint32_t offset);

// The cursor member pack (0x83D3CC18): a session key byte. (As in cursor_netsync_pending.h.)
netPackInst_s* netPackGetCursorMemberPack();

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), meLiveMsgsInstReleaseDataBuffer(buffer) (the outbox buffer's use
// count lowered, inlined by the original) and liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, offset)
// (sub_822308F0). (As in cursor_netsync_pending.h.)
using live::meLiveMsgsInstReleaseDataBuffer;
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);

// liveMsgsOutboxSendEx(a, key, b, msgId, properties, data, extra, extraBits, address, c, d, e, f) (sub_82230E28). (As
// in cursor_netsync_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own), its
// state (+12), its member table (+176, 68 bytes a member, the member's user at +4), a user's flags (+12, bit 0
// connected), the member count (+460) and the member numbers (+468). Read inline. liveSessionGroupGetAddress(members,
// member) (sub_82235540): where a member's box is. (As in cursor_netsync_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

}  // namespace detip::native::platform::online

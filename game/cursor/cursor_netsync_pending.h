#pragma once

// cursor_netsync, native: what the cursor's net sync calls that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native. Signatures repeat the ones
// other pending headers already have, word for word.
//
// The net packs and the live sessions and messages are declared in platform::online, as game/avatar/avatar_pending.h
// and the crate's entity_avatar_pinata_crate_net.h have them (their netPackInst_s layout is repeated here, as the crate
// repeats it, since the cursor builds its own packs). This header must not be included beside either of those.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_types.h"
#include "game/cursor/cursor_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"
#include "platform/platform_online_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveSessionInst_s;     // a live session
struct liveSessionMember_s;   // a session's member table
struct liveSessionUser_s;     // a session user (a message's sender)
struct liveMsg_s;             // a received live message
struct liveMsgAddress_s;      // where a live message came from
struct liveMsgsInboxHandler_s;  // a registered message handler

// netPackInstCompressTo(pack, buffer, data, index, extraOffset) (sub_8224E998) and netPackInstCompressFrom
// (sub_8224EAE0), meNetPackSetValues(entry) (sub_8224EC30) and meNetPackRecalculateBitOffsets(pack) (sub_8224ECC0).
// (As in avatar_pending.h.)
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);
void meNetPackSetValues(netPackEntry_s* entry);
void meNetPackRecalculateBitOffsets(netPackInst_s* pack);

// The pinata pack workspace (0x83DBE370, netPackInst_s of 16 bytes each): the pack instance at byte `offset` into it.
// (As in entity_avatar_pinata_crate_net.h.)
netPackInst_s* netPackPinataGetPack(uint32_t offset);

// The cursor member pack (0x83D3CC18): a session key byte. (As in entity_avatar_pinata_crate_net.h.)
netPackInst_s* netPackGetCursorMemberPack();

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id. (As in
// asset_pending.h, which declares it in namespace live.)
netPackInst_s* liveMsgsInstGetOnlineHeaderPack();

// The cursor's own pack entries, constant data of the original (netPackEntry_s, 52 bytes each): the tool pack's one
// (0x82BDA204), the create pack's 4 (0x82BDA378) and the update pack's 5 (0x82BDA448).
enum class netPackCursorEntries : uint32_t {
  kTool,
  kCreate,
  kUpdate,
};

netPackEntry_s* netPackGetCursorEntries(netPackCursorEntries table);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). A
// session's state at +12 and its member table at +176 (68 bytes a member, the member's user at +4); a user's flags at
// +12 (bit 0 connected); the member count (+460) and the member numbers (+468). Read inline. (As in avatar_pending.h
// and entity_avatar_pinata_crate_net.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);

// liveSessionGroupGetAddress(members, member) (sub_82235540): where a member's box is. (As in
// entity_avatar_pinata_crate_net.h.)
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// The live message buffers, unpacking and sends (as in entity_avatar_pinata_crate_net.h): meLiveMsgsInstGetDataBuffer
// (sub_8222ED40) and the release it inlines, liveMsgsInstUnpackUsingStaticBufferForEx (sub_822308F0),
// liveMsgsOutboxSendEx (sub_82230E28), a session's host address (+116) with meLiveSessionGroupSendToSingleBox
// (sub_822342A0), and liveSessionGroupSendMessage (sub_82234160).
using live::meLiveMsgsInstReleaseDataBuffer;
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
const liveMsgAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t a, uint32_t b, uint32_t c, uint32_t msgId, uint32_t channel, uint32_t d, const void* data, uint32_t bits, uint32_t e);

}  // namespace detip::native::platform::online

namespace detip::native::live {

struct liveSessionUser_s;
struct liveNetworkAddress_s;

// liveMsgsInboxRegisterHandler(handler, min, max, iAmWhiteNoise, context) (sub_8222EF98): the handler of the message
// ids min to max, given the sender, the message, the bit its data starts at, the sender's address and the context.
// Native in game/live, declared as live.h and live_types.h have it.
using liveMsgsInboxHandlerFunc = uint32_t (*)(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
uint32_t liveMsgsInboxRegisterHandler(liveMsgsInboxHandlerFunc handler, uint32_t min, uint32_t max, int32_t iAmWhiteNoise, void* context);

// Whether the user group's slot of a user holds a user (the first word of its 72 bytes at 0x82C4AC80). (As in
// asset_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

}  // namespace detip::native::live

namespace detip::native::ui {

// The index of the ui system's signed in user (MeUiSystemInst, 0x83DBD4C0 +0x2C). (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::ml {

// mlNetPosXZCompressTo(buffer, pos, bit, scene, full) (sub_822489B0) and mlNetPosXZCompressFrom (sub_82248AA8): a
// position's x and z packed for the scene; the bits written or read. (As in support_pinata_avatar_pending.h.)
uint32_t mlNetPosXZCompressTo(uint8_t* buffer, const mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);
uint32_t mlNetPosXZCompressFrom(const uint8_t* buffer, mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);

}  // namespace detip::native::ml

namespace detip::native::net {

// netDeadReckoningUpdate(reckoning, newPos, current, velocity) (sub_8224D138). (As in actor_pending.h.)
void netDeadReckoningUpdate(netDeadReckoningInst_s* reckoning, const ml::mlVec* newPos, const ml::mlVec* current, const ml::mlVec* velocity);

}  // namespace detip::native::net

namespace detip::native::pad {

// The pad's flags (+232). Read inline. The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the
// word at +0x14): its two sticks (four floats from its +20). Written inline. (As in actor_pending.h.)
uint32_t padInfoGetFlags(const padInfo_s* pad);
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a pending game id patch up

// gameIdFindOwner(id, a, b) (sub_82221FE8). (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameIdPatchupAddTask(id, slot, callback, userData) (sub_82221B28): a task that fills slot with the object of id once
// it exists, and calls callback. (As in bif_pending.h.)
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);

}  // namespace detip::native::game

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::pinataactor {

// pinataactorNetSyncSendPosToHost(actor, pos) (sub_8250F9C8): an actor's position sent to the host.
void pinataactorNetSyncSendPosToHost(avatar::avatarInst_s* actor, const ml::mlVec* pos);

}  // namespace detip::native::pinataactor

namespace detip::native::cursor {

// ---------------------------------------------------------------------------------------------------------------------
// Cursor functions cursor.h does not declare yet (their files are being converted)
// ---------------------------------------------------------------------------------------------------------------------

// cursor_area.cpp: cursorAreaClear(area) (sub_822BFAF0), cursorAreaPushVertex(area, pos, yaw) (sub_822BFB78; the
// original passes a fourth word, 1, it does not read), cursorAreaPopVertex(area) (sub_822BFC08) and
// cursorAreaApplyRemoteAction(area, action) (sub_822BFE80). (The first three as in entity_avatar_pinata_spade_pending.h.)
void cursorAreaClear(cursorArea_s* area);
uint32_t cursorAreaPushVertex(cursorArea_s* area, const ml::mlVec* pos, float yaw);
uint32_t cursorAreaPopVertex(cursorArea_s* area);
void cursorAreaApplyRemoteAction(const cursorArea_s* area, uint32_t action);

// cursor_cookiecutter.cpp: cursorCookieCutterInit(cursor) (sub_822C47A0) and cursorCookieCutterSpawnCells(cursor, pos,
// radius) (sub_822C5478; the second as in support_pinata_animal_pending.h).
void cursorCookieCutterInit(cursorInst_s* cursor);
void cursorCookieCutterSpawnCells(cursorInst_s* cursor, const ml::mlVec* pos, float radius);

// cursor_camera.cpp: the camera's avatar (+0, the avatar the cursor points with). Read inline.
avatar::avatarInst_s* cursorCameraGetAvatar(const cursorCamera_s* camera);

// ---------------------------------------------------------------------------------------------------------------------
// The marker (stage 1 cursor_marker.cpp and cursor_marker/), for the marker's agent to define
// ---------------------------------------------------------------------------------------------------------------------

// The marker's packs (0x83DBD5A8): its mode pack (+16), whose first entry is the marker's mode.
platform::online::netPackInst_s* cursorMarkerNetSyncGetModePack();

// cursorMarkerHandleProcessingReply(marker, granted) (sub_822DFA20). (As in support_pinata_shop_pending.h.)
void cursorMarkerHandleProcessingReply(cursorMarker_s* marker, uint32_t granted);

// cursorMarkerSetMarkerMode(marker, mode, a) (sub_822DBA30). (As in cursor_tool_bag_pending.h.)
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0). (As in support_pinata_actor_pending.h.)
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);

// cursorMarkerCrateShowTargetInfo(marker, target) (sub_822CD620; as in entity_avatar_pinata_crate_pending.h) and
// cursorMarkerCrateUnpackNext(marker) (sub_822CCF70).
uint32_t cursorMarkerCrateShowTargetInfo(cursorMarker_s* marker, avatar::avatarInst_s* target);
void cursorMarkerCrateUnpackNext(cursorMarker_s* marker);

// cursorMarkerNetSyncSendAck(cursor) (sub_822D67C0; as in support_pinata_shop_pending.h), cursorMarkerNetSyncSendRecoil
// (marker, recoil) (sub_822D1DA8; as in entity_avatar_pinata_crate_pending.h) and cursorMarkerNetSyncHandleShopReply
// (marker) (sub_822D6908).
void cursorMarkerNetSyncSendAck(cursorInst_s* cursor);
void cursorMarkerNetSyncSendRecoil(cursorMarker_s* marker, uint32_t recoil);
void cursorMarkerNetSyncHandleShopReply(cursorMarker_s* marker);

// The marker's net sync message handlers (stage 1 cursor_marker/cursor_marker_netsync.cpp), each given the marker or
// the cursor (and the sender of a request the host answers), the received data and the bit it starts at:
// HandleMarkerReset (sub_822D1F48), HandleSelectRequest (sub_822D2208), HandleSelect (sub_822D28B8),
// HandlePickUpRequest (sub_822D2B48), HandlePickUp (sub_822D2F90), HandleDrop (sub_822D3358), HandlePlantSeedRequest
// (sub_822D3778), HandlePlantSeed (sub_822D3AB0), HandlePackIntoCrateRequest (sub_822D3CD8), HandleUnpackCrateRequest
// (sub_822D4038), HandleUnpackCrateReply (sub_822D4338), HandlePlaceAvatarRequest (sub_822D4608),
// HandleUnpackItemRequest (sub_822D4B38), HandleUnpackReply (sub_822D4E48), HandleFinishUnpackingRequest
// (sub_822D52A0), HandleFinishUnpackingReply (sub_822D5570), HandleUndoUnpackRequest (sub_822D57E8),
// HandleClearUnpackedRequest (sub_822D5C38), HandleBagUseRequest (sub_822D6398) and HandleFertiliserUseReply
// (sub_822D66F0).
void cursorMarkerNetSyncHandleMarkerReset(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleSelectRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleSelect(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandlePickUpRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
uint32_t cursorMarkerNetSyncHandlePickUp(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset);
uint32_t cursorMarkerNetSyncHandleDrop(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandlePlantSeedRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandlePlantSeed(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandlePackIntoCrateRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleUnpackCrateRequest(platform::online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleUnpackCrateReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandlePlaceAvatarRequest(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleUnpackItemRequest(platform::online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleUnpackReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleFinishUnpackingRequest(platform::online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleFinishUnpackingReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleUndoUnpackRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleClearUnpackedRequest(platform::online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleBagUseRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorMarkerNetSyncHandleFertiliserUseReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);

// cursorMarkerNetSyncRequestClearUnpacked(marker, crate) (sub_822D5AA0), cursorMarkerNetSyncSendFertiliserPileUseReply
// (cursor, granted, item) (sub_822D5FB0) and cursorMarkerNetSyncTakeUnpackReply (sub_822D4F20), the game id patch up's
// callback that takes an undone unpack's item once it exists.
void cursorMarkerNetSyncRequestClearUnpacked(cursorMarker_s* marker, avatar::avatarInst_s* crate);
void cursorMarkerNetSyncSendFertiliserPileUseReply(cursorInst_s* cursor, uint32_t granted, uint32_t item);
void cursorMarkerNetSyncTakeUnpackReply(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

}  // namespace detip::native::cursor

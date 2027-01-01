#pragma once

// cursor_marker_netsync, native (stage 2): the marker's net sync (stage 1 game/cursor/cursor_marker/
// cursor_marker_netsync.cpp): its packs set up, and its live messages. A guest's marker asks the host (select, pick up,
// plant, pack and unpack crates, place, the bag and the fertiliser pile), the host answers the asking box alone, and
// what the marker does is sent to every member. Each sender packs a data buffer and lets it go; each handler is given
// the received data and the bit it starts at (and the sender of a request the host answers).
//
// Where the cursor's headers (cursor_netsync_pending.h, cursor_tool/cursor_tool_bag_pending.h) declared a function of
// this file first, the signature here is theirs word for word.

#include <cstdint>

#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::platform::online {

struct netPackInst_s;
struct liveSessionUser_s;

}  // namespace detip::native::platform::online

namespace detip::native::cursor {

// The marker's mode pack (the second of the marker packs at 0x83DBD5A8, +16), whose one entry is the marker's mode.
platform::online::netPackInst_s* cursorMarkerNetSyncGetModePack();

// The packs set up (game_live_main's start up calls it).
void cursorMarkerNetSyncInitDataTable();

// Picking up: the request (`argument` kept in the marker's request), and the item an unpack reply names taken once its
// game id resolves (a game id patch up callback; userData is the cursor).
void cursorMarkerNetSyncRequestPickUp(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t argument);
void cursorMarkerNetSyncTakeUnpackReply(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

// The cursor moved to the position a message carries at bit `offset`; the bits read (64 when full, else 30).
uint32_t _cursorMarkerNetSyncSetUpdatedCursorPositionFromTheStuffThatsInTheLiveMessageWillYou(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset, uint32_t full);

// Sends: two avatars (value goes with a first avatar of type 388), an avatar and a position, the recoil, a select
// request (kind 1 or 17 waits without a timeout), the marker's mode, an item rotated, a select, a pick up request, a
// pick up and a drop.
void cursorMarkerNetSyncSend2xAvatar(cursorInst_s* cursor, avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t value);
void cursorMarkerNetSyncSendAvatarAndPos(cursorInst_s* cursor, avatar::avatarInst_s* avatar, const ml::mlVec* pos);
void cursorMarkerNetSyncSendRecoil(cursorMarker_s* marker, uint32_t recoil);
void cursorMarkerNetSyncSendSelectRequest(cursorInst_s* cursor, int32_t kind);
void cursorMarkerNetSyncSendMarkerMode(cursorMarker_s* marker);
void cursorMarkerNetSyncSendRotateItem(cursorMarker_s* marker);
void cursorMarkerNetSyncSendSelect(cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void meSendPickUpRequest(cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void cursorMarkerNetSyncSendPickUp(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t flag);
void cursorMarkerNetSyncSendDrop(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

// Planting and packing: the ack, the plant request (stage 1 callers pass a fourth word the original does not read),
// the plant, the pack into crate, undo packing and start unpack requests.
void cursorMarkerNetSyncSendAck(cursorInst_s* cursor);
void cursorMarkerNetSyncSendPlantSeedRequest(cursorInst_s* cursor, avatar::avatarInst_s* target, uint32_t flag);
void cursorMarkerNetSyncSendPlantSeed(cursorInst_s* cursor, avatar::avatarInst_s* seed, avatar::avatarInst_s* target);
void cursorMarkerNetSyncSendPackIntoCrateRequest(cursorMarker_s* marker, avatar::avatarInst_s* item, avatar::avatarInst_s* crate);
void cursorMarkerNetSyncRequestUndoPacking(cursorMarker_s* marker, avatar::avatarInst_s* item);
void cursorMarkerNetSyncRequestStartUnpackCrate(cursorMarker_s* marker, avatar::avatarInst_s* crate);

// Unpacking and placing: place, unpack item `index` (-1 for none), drop an unpacked item (the accessory's tag and
// colour), finish, undo (with a value and another avatar or null) and clear requests.
void cursorMarkerNetSyncRequestPlaceAvatar(cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void cursorMarkerNetSyncRequestUnpackItem(cursorMarker_s* marker, avatar::avatarInst_s* crate, int32_t index);
void cursorMarkerNetSyncRequestDropUnpackedItem(cursorInst_s* cursor, avatar::avatarInst_s* item, int32_t tag, int32_t colour);
void cursorMarkerNetSyncRequestFinishUnpacking(cursorMarker_s* marker, avatar::avatarInst_s* crate);
void cursorMarkerNetSyncRequestUndoUnpacking(cursorMarker_s* marker, avatar::avatarInst_s* crate, uint32_t value, avatar::avatarInst_s* other);
void cursorMarkerNetSyncRequestClearUnpacked(cursorMarker_s* marker, avatar::avatarInst_s* crate);

// The fertiliser pile and the bag: the pile request and the host's reply (granted and the tool level), and the bag
// request (the tag, whether it came from the shop and whether it is trap bait).
void cursorMarkerNetSyncRequestFertiliserPileUse(cursorInst_s* cursor, avatar::avatarInst_s* pile);
void cursorMarkerNetSyncSendFertiliserPileUseReply(cursorInst_s* cursor, uint32_t granted, uint32_t item);
void cursorMarkerNetSyncRequestBagUse(cursorInst_s* cursor, int32_t tag, uint32_t fromShop, uint32_t trapBait);

// The message handlers (cursorNetSync_meMsgHandler passes each its message). HandlePickUp and HandleDrop return
// 0x140A05 for an avatar out of the scene, else 0.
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
void cursorMarkerNetSyncHandleShopReply(cursorMarker_s* marker);

}  // namespace detip::native::cursor

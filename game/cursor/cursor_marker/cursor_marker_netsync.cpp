// cursor_marker_netsync, native: the marker's net sync (stage 1 game/cursor/cursor_marker/cursor_marker_netsync.cpp):
// its packs (0x83DBD5A8) set up, and its live messages. A guest's marker asks the host (select, pick up, plant, pack
// and unpack crates, place, the bag and the fertiliser pile), the host answers the asking box alone, and what the
// marker does is sent to every member. Each sender packs a data buffer with the cursor's session key and its fields and
// lets the buffer go; each handler reads them back in the same order.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_netsync.h"
#include "game/cursor/cursor_netsync_pending.h"
#include "game/cursor/cursor_netsync_support.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole_types.h"
#include "game/garden/garden.h"
#include "game/net/net_pack_init.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

namespace {

namespace online = platform::online;
using avatar::avatarInst_s;
using online::netPackInst_s;
using namespace netsync;

// ---------------------------------------------------------------------------------------------------------------------
// The marker packs, the live messages and the fields the messages read
// ---------------------------------------------------------------------------------------------------------------------

// The marker packs (0x83DBD5A8, netPackInst_s of 16 bytes each): the first (3 entries, which no message of this file
// reads), the mode pack (+16: the marker's mode) and the word pack (+32: an unpacked item's index, the marker's crate
// count and the crate's count).
struct MarkerPacks {
  netPackInst_s main;
  netPackInst_s mode;
  netPackInst_s word;
};

MarkerPacks& Packs() {
  static MarkerPacks packs{};
  return packs;
}

netPackInst_s* WordPack() {
  return &Packs().word;
}

// The live message ids of the marker.
constexpr uint32_t kMsgTwoAvatars = 118;
constexpr uint32_t kMsgAvatarAndPos = 119;
constexpr uint32_t kMsgRecoil = 263;
constexpr uint32_t kMsgSelectRequest = 264;
constexpr uint32_t kMsgSelectReply = 265;
constexpr uint32_t kMsgSelect = 266;
constexpr uint32_t kMsgMarkerMode = 267;
constexpr uint32_t kMsgRotateItem = 268;
constexpr uint32_t kMsgPickUpRequest = 272;
constexpr uint32_t kMsgPickUpReply = 273;
constexpr uint32_t kMsgPickUp = 274;
constexpr uint32_t kMsgDrop = 275;
constexpr uint32_t kMsgPlantSeedRequest = 276;
constexpr uint32_t kMsgPlantSeed = 278;
constexpr uint32_t kMsgPackIntoCrateRequest = 279;
constexpr uint32_t kMsgUndoPackingRequest = 280;
constexpr uint32_t kMsgPlaceRequest = 281;
constexpr uint32_t kMsgPlaceReply = 282;
constexpr uint32_t kMsgDropUnpackedItemRequest = 283;
constexpr uint32_t kMsgUnpackCrateRequest = 284;
constexpr uint32_t kMsgUnpackCrateReply = 285;
constexpr uint32_t kMsgUnpackItemRequest = 286;
constexpr uint32_t kMsgUnpackItemReply = 287;
constexpr uint32_t kMsgFinishUnpackingRequest = 288;
constexpr uint32_t kMsgFinishUnpackingReply = 289;
constexpr uint32_t kMsgUndoUnpackRequest = 290;
constexpr uint32_t kMsgUndoUnpackReply = 291;
constexpr uint32_t kMsgClearUnpackedRequest = 293;
constexpr uint32_t kMsgClearUnpackedReply = 294;
constexpr uint32_t kMsgAck = 295;
constexpr uint32_t kMsgFertiliserPileRequest = 297;
constexpr uint32_t kMsgFertiliserPileReply = 298;
constexpr uint32_t kMsgBagUseRequest = 300;
constexpr uint32_t kMsgBagUseReply = 301;

// The rotate message goes on channel 0.
constexpr uint32_t kRotateChannel = 0;

// The session the plant handler asks whether the cursor's user is local in (the current group).
constexpr uint32_t kCurrentSession = 101;

// The pinata pack workspace's packs (byte offsets into it) beside the ones cursor_netsync_support.h names: the two
// avatar message's value (+320) and a home's part count (+640) and part (+656). The others: the bag and fertiliser
// reply's item and a dropped item's tag are the callout tag pack (+272), a dropped item's colour the accessory colour
// pack (+416), the undo value the tool action value pack (+432) and the fertiliser pile reply's item the tool level
// pack (+368).
constexpr uint32_t kTwoAvatarValuePack = 320;
constexpr uint32_t kHomePartCountPack = 640;
constexpr uint32_t kHomePartPack = 656;

// The bits a position's x and z take packed (mlNetPosXZCompressTo, not full).
constexpr uint32_t kPosXZBits = 30;
constexpr uint32_t kPosXZFullBits = 64;

// What a handler returns for an avatar out of the scene.
constexpr uint32_t kErrorNotInScene = 0x00140A05;

// The tags and tag classes the messages test.
constexpr int32_t kTagWithValue = 388;
constexpr int32_t kTagCrate = 173;
constexpr int32_t kClassPinata = 10;
constexpr int32_t kClassHome = 18;
constexpr int32_t kClassSeedHole = 29;
constexpr int32_t kClassCrate = 41;
constexpr int32_t kClassBagTarget = 43;

// The abilities the host asks about.
constexpr uint32_t kAbilityUnpack = 4;
constexpr uint32_t kAbilityPickUp = 10;
constexpr uint32_t kAbilityPackIntoCrate = 122;

// What the marker sets the request kind to for a select request of kind 1 and 17.
constexpr int32_t kSelectKindFirst = 1;
constexpr int32_t kSelectKindSecond = 17;
constexpr uint32_t kRequestKindPickUp = 1;
constexpr uint32_t kRequestKindSelectFirst = 4;
constexpr uint32_t kRequestKindSelectSecond = 5;

// The marker's select argument while a pick up is asked for.
constexpr uint32_t kSelectArgumentPickUp = 2;

// The owner an item the marker unpacks is given (the cursor).
constexpr int32_t kOwnerCursor = 8;

// An unpack item request's index for none.
constexpr int32_t kNoIndex = -1;

// The tool a marker reset keeps: the cursor tool at level 1.
constexpr int32_t kKeptToolLevel = 1;

// The tool the cursor opens next after a marker reset (cursorInst_s nextKind and nextSub), and the cursor modes it goes
// through.
constexpr int32_t kResetNextKind = 0;
constexpr int32_t kResetNextSub = 1;
constexpr uint32_t kCursorModeClosed = 0;
constexpr uint32_t kCursorModeReset = 2;

// The modes a marker is set to with the mode argument 3 (a recoil).
constexpr uint32_t kSetModeRecoil = 3;

// A crate a pack into crate request adds to: one of the crate tag ready to send.
constexpr int32_t kCrateModeReadyToSend = 2;

// A juice that can be packed: owned by nobody, its property bits below 24 clear.
constexpr uint32_t kPackablePropsMask = 0xFFFFFF;

// The fertiliser reply's refusal shown by the bag avatar for 3 seconds (0x8212B3DC), as reason 3, or 2 with the second
// flag.
constexpr float kRefusalTime = 3.0f;
constexpr uint32_t kRefusalReason = 2;

// The shop players (0x83DC1FA8, a list each): nine; the shop modes the reply acts on: back to the items (106), leaving
// the shop (82) and the target shown (136).
constexpr int32_t kShopPlayerCount = 9;
constexpr int32_t kShopPlayerNever = 12;
constexpr int32_t kShopModeItems = 106;
constexpr int32_t kShopModeExit = 82;
constexpr int32_t kShopModeTarget = 136;

// ---------------------------------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------------------------------

// An avatar's tag class as the original compares it (signed).
int32_t TagClassOf(const avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// An avatar's game id (+20). Retail packs a missing avatar's from guest address 20, which reads zero; a zeroed id
// stands in for it.
const obj::gameIdComplete_s* GameIdOf(const avatarInst_s* avatar) {
  static const obj::gameIdComplete_s kNone{};
  return avatar != nullptr ? &avatar->objectInstance._id.complete : &kNone;
}

// The cursor's unpacking counted: started (the lock set and the hold count raised) unless it is set, or ended (the lock
// cleared and the hold count lowered) when it is set.
void StartUnpacking(cursorInst_s* cursor) {
  if (cursor->locks.unpacking == 0) {
    const int32_t count = cursor->holdCount;
    cursor->locks.unpacking = 1;
    cursor->holdCount = count + 1;
  }
}

void EndUnpacking(cursorInst_s* cursor) {
  if (cursor->locks.unpacking != 0) {
    const int32_t count = cursor->holdCount;
    cursor->locks.unpacking = 0;
    cursor->holdCount = count - 1;
  }
}

// The cursor moved to the x and z a message carries at `offset` (at its own height). Returns the bits read.
uint32_t MoveCursorToSentPos(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset, uint32_t full) {
  ml::mlVec sent{};
  const uint32_t bits = ml::mlNetPosXZCompressFrom(buffer, &sent, offset, cursor->base.scene, static_cast<int32_t>(full));
  ml::mlVec pos{};
  pos = {sent.x, cursor->position.y, sent.z};
  cursorInstSetPosAndRot(cursor, &pos, nullptr, 0u);
  return bits;
}

// The cursor's session key packed at bit 0 of a message buffer. Returns its bits.
uint32_t PackCursorKey(uint8_t* buffer, const cursorInst_s* cursor) {
  const uint32_t word = KeyWord(cursor->sessionKey);
  CompressTo(KeyPack(), buffer, &word, 0u, 0u);
  return FirstEntryBits(KeyPack());
}

// A word packed through the pinata bool pack (the original's inline flag) at a bit. Returns its bits.
uint32_t PackFlag(uint8_t* buffer, bool value, uint32_t bit) {
  const uint32_t word = value ? 1u : 0u;
  CompressTo(PinataPack(kBoolPack), buffer, &word, 0u, bit);
  return FirstEntryBits(PinataPack(kBoolPack));
}

// A word packed through a pack's first entry at a bit.
void PackWord(const netPackInst_s* pack, uint8_t* buffer, uint32_t value, uint32_t bit) {
  CompressTo(pack, buffer, &value, 0u, bit);
}

// liveSessionSendMessage to every member of the current session (sub_822340F8(0, 2, -1, 1, ...)).
void SendToSession(uint32_t msgId, const uint8_t* buffer, uint32_t bits) {
  online::liveSessionSendMessage(0u, 2u, 0xFFFFFFFFu, 1u, msgId, kChannel, 0u, buffer, bits);
}

// A request's answer to the box it came from (msgId): the cursor's session key and whether it was granted. The original
// packs the answer over the received data buffer (the live message handler's own, which it lets go afterwards), so the
// buffer is written here as it was.
void SendGrantReply(const cursorInst_s* cursor, const uint8_t* received, bool granted, uint32_t msgId) {
  uint8_t* buffer = const_cast<uint8_t*>(received);
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  const uint32_t bits = PackFlag(buffer, granted, keyBits) + keyBits;
  SendToMember(cursor->sessionKey, msgId, buffer, bits);
}

// The bit a position goes at in an avatar and position message, and the bit after it (the common avatar packs' first).
uint32_t AvatarPosBit() {
  return EntryBit(online::netPackCommonGetAvatarPosPack(), 1u);
}

uint32_t AvatarPosEndBit() {
  return PackBits(online::netPackCommonGetAvatarPosPack());
}

// The cursor's scene's first ignore list, which the original reads from guest address 52 when the scene is missing; a
// missing scene adds nothing here.
cursorTargetList_s* SceneIgnoreList(app::appScene_s* scene) {
  cursorMain_s* cursors = util::SceneCursors(scene);
  return cursors != nullptr ? cursors->ignoreLists[0].get() : nullptr;
}

// The unpacked item a reply carries: carried by the marker (UnpackCrate), at the head of the cursor's scene's first
// ignore list and owned by the cursor.
void CarryUnpackedItem(cursorMarker_s* marker, avatarInst_s* item, app::appScene_s* scene) {
  marker->mode = kMarkerModeUnpackCrate;
  cursorTargetList_s* list = SceneIgnoreList(scene);
  if (list != nullptr) {
    // The original passes a fourth word, 0, which the native definition does not take.
    cursorTargetListAddAvatarToHead(list, item, marker->cursor);
  }
  support::supportPinataMsg_Send_SetOwner(item, kOwnerCursor);
}

// A crate whose unpacking finished: its juice marked possible to interact with, and that sent unless a session of this
// box runs that it does not host (the session's word at +484).
void MarkJuiceUnpacked(avatarInst_s* crate) {
  // Retail reads a missing crate's juice from guest address 120 (zero).
  if (crate == nullptr) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(crate);
  if (juice == nullptr) {
    return;
  }
  juice->interactionPossible = 1;
  online::liveSessionInst_s* session = online::liveSessionsGetByKey(0u);
  if (session == nullptr || online::liveSessionInstGetState(session) == 0 || online::liveSessionInstGetIsHost(session) != 0) {
    pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1u, juice->floaticons.pulseActive);
  }
}

// The game id an unpacking cursor waits for (the object its patch up slot holds), or one of no object: its words
// cleared and its key -1 (the original leaves the last byte as it was; it is zero here).
obj::gameIdComplete_s WaitingGameId(const cursorInst_s* cursor) {
  obj::gameIdComplete_s gameId{};
  const avatarInst_s* waiting = cursor->patchupData;
  if (waiting != nullptr) {
    obj::objIdCopyComplete(&waiting->objectInstance, &gameId);
  } else {
    gameId.id = 0;
    gameId.unknown_03 = 0;
    gameId.key = 0xFF;
    gameId.save = 0;
  }
  return gameId;
}

// The crate's count of units in use (+3820). Retail reads a missing crate's from guest address 3820 (zero).
uint32_t CrateCount(const avatarInst_s* crate) {
  return crate != nullptr ? entity::CrateOf(crate)->storage.numOfObj : 0u;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The packs, the pick up request, the unpack reply's patch up and the cursor moved to a sent position
// ---------------------------------------------------------------------------------------------------------------------

netPackInst_s* cursorMarkerNetSyncGetModePack() {
  return &Packs().mode;
}

// cursorMarkerNetSyncInitDataTable(): the marker packs set up on their entries.
void cursorMarkerNetSyncInitDataTable() {
  MarkerPacks& packs = Packs();
  net::InitPack(&packs.main, online::netPackGetMarkerEntries(online::netPackMarkerEntries::kMain), 3);
  net::InitPack(&packs.mode, online::netPackGetMarkerEntries(online::netPackMarkerEntries::kMode), 1);
  net::InitPack(&packs.word, online::netPackGetMarkerEntries(online::netPackMarkerEntries::kWord), 1);
}
DETIP_NATIVE(sub_822D1A68, cursorMarkerNetSyncInitDataTable);

// cursorMarkerNetSyncRequestPickUp(marker, avatar, argument): the host asked to let the cursor pick the avatar up, the
// avatar's game id and the argument kept and the marker waiting in the processing mode.
void cursorMarkerNetSyncRequestPickUp(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t argument) {
  meSendPickUpRequest(marker->cursor, avatar);
  marker->request.gameId = *GameIdOf(avatar);
  marker->request.argument = argument;
  marker->selectArgument = kSelectArgumentPickUp;
  marker->request.kind = kRequestKindPickUp;
  cursorMarkerSetMarkerMode(marker, static_cast<uint32_t>(kMarkerModeProcessing), kSetModeRecoil);
}
DETIP_NATIVE(sub_822D29A0, cursorMarkerNetSyncRequestPickUp);

// cursorMarkerNetSyncTakeUnpackReply(avatar, id, cursor) (name proposed; the game id patch up's callback): the marker no
// longer waits, the cursor's unpacking ended, and the avatar the host unpacked picked up from the cursor's crate.
void cursorMarkerNetSyncTakeUnpackReply(avatarInst_s* avatar, [[maybe_unused]] const obj::gameIdComplete_s* id, void* userData) {
  cursorInst_s* cursor = static_cast<cursorInst_s*>(userData);
  cursorMarker_s* marker = cursor->marker;
  cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
  EndUnpacking(marker->cursor);
  cursorMarkerCratePickUpUnpackedAvatar(marker, cursor->crate, avatar);
}
DETIP_NATIVE(sub_822D4F20, cursorMarkerNetSyncTakeUnpackReply);

// _cursorMarkerNetSyncSetUpdatedCursorPositionFromTheStuffThatsInTheLiveMessageWillYou(cursor, buffer, offset, full):
// the cursor moved to the position the message carries (at its own height). Returns the bits of the position: 64 when
// full, else 30.
uint32_t _cursorMarkerNetSyncSetUpdatedCursorPositionFromTheStuffThatsInTheLiveMessageWillYou(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset, uint32_t full) {
  if (cursor != nullptr) {
    MoveCursorToSentPos(cursor, buffer, offset, full);
  }
  return full != 0 ? kPosXZFullBits : kPosXZBits;
}
DETIP_NATIVE(sub_822D6A40, _cursorMarkerNetSyncSetUpdatedCursorPositionFromTheStuffThatsInTheLiveMessageWillYou);

// cursorMarkerNetSyncHandleFertiliserUseReply(cursor, buffer, offset): the host's answer to a bag request read
// (granted, the item, and a second flag); the marker stops waiting; granted debits the player for the item, else a bag
// tool's avatar shows the refusal for 3 seconds (reason 3, or 2 with the second flag).
void cursorMarkerNetSyncHandleFertiliserUseReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t granted = 0;
  uint32_t item = 0;
  uint32_t flag = 0;
  const uint32_t at = UnpackBool(buffer, &granted, offset) + offset;
  const netPackInst_s* itemPack = PinataPack(kCalloutTagPack);
  CompressFrom(itemPack, buffer, &item, 0u, at);
  UnpackBool(buffer, &flag, FirstEntryBits(itemPack) + at);
  cursorMarkerSetWaitingForLiveReply(cursor->marker, 0u, 0u);
  if (granted != 0) {
    entity::entityAvatarPinataBag_meDebitPlayerForItem(static_cast<int32_t>(item));
    return;
  }
  // Retail reads a missing tool's avatar from guest address 60 (zero).
  cursorTool_s* tool = cursor->tool;
  if (tool == nullptr) {
    return;
  }
  avatarInst_s* avatar = tool->avatar;
  if (avatar == nullptr || tool->type != kCursorToolBag) {
    return;
  }
  entity::entityAvatarPinataBagInst_s* bag = entity::BagOf(avatar);
  bag->placeTimer = kRefusalTime;
  bag->placeReason = (flag == 0 ? 1u : 0u) + kRefusalReason;
}
DETIP_NATIVE(sub_822D66F0, cursorMarkerNetSyncHandleFertiliserUseReply);

// cursorMarkerNetSyncHandlePickUp(marker, buffer, offset): the avatar another box's cursor picked up (a flag and its
// game id): what the marker and any other cursor carry dropped, the avatar landed and carried. Returns 0x140A05 for an
// avatar out of the scene, else 0.
uint32_t cursorMarkerNetSyncHandlePickUp(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  obj::gameIdComplete_s gameId{};
  const uint32_t bits = UnpackBool(buffer, &flag, offset);
  UnpackGameId(buffer, &gameId, bits + offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  if (avatar == nullptr || cursorMarkerGetPickedUp(marker) == avatar) {
    return 0;
  }
  if (avatar->scene == nullptr) {
    return kErrorNotInScene;
  }
  cursorMarkerDrop(marker, 1u);
  cursorInst_s* carrier = cursorMainGetCursorCarryingAvatar(avatar);
  if (carrier != nullptr) {
    cursorMarkerDrop(carrier->marker, 1u);
  }
  support::supportPinataMsg_Send_ForceAvatarUnSquashAndLand(avatar);
  cursorMarkerCarry(marker, avatar, flag, 0u, 0u);
  return 0;
}
DETIP_NATIVE(sub_822D2F90, cursorMarkerNetSyncHandlePickUp);

// cursorMarkerNetSyncHandleUnpackReply(cursor, buffer, offset) (name proposed): the crate's game id and whether the
// host unpacked; when it did, a patch up task waits for the unpacked avatar's game id to resolve; when not, the marker
// stops waiting, the unpacking ends and the player is warned the crate's garden is low on space.
void cursorMarkerNetSyncHandleUnpackReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t granted = 0;
  obj::gameIdComplete_s crateId{};
  obj::gameIdComplete_s avatarId{};
  UnpackGameId(buffer, &crateId, offset);
  avatarInst_s* crate = FindOwner(&crateId);
  const uint32_t at = offset + kGameIdBits;
  const uint32_t bits = UnpackBool(buffer, &granted, at);
  if (granted != 0) {
    UnpackGameId(buffer, &avatarId, bits + at);
    cursor->patchupTask = game::gameIdPatchupAddTask(&avatarId, &cursor->patchupData, cursorMarkerNetSyncTakeUnpackReply, cursor);
    return;
  }
  cursorMarkerSetWaitingForLiveReply(cursor->marker, 0u, 0u);
  EndUnpacking(cursor);
  entity::entityAvatarPinataCrateWarnPlayerOfLowSpace(crate, static_cast<uint8_t>(cursor->sessionKey));
}
DETIP_NATIVE(sub_822D4E48, cursorMarkerNetSyncHandleUnpackReply);

// ---------------------------------------------------------------------------------------------------------------------
// Two avatars, an avatar and a position, the recoil, the marker reset and selecting
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerNetSyncSend2xAvatar(cursor, first, second, value): two avatars' game ids and the cursor's session key sent
// to the host (118), with `value` when the first avatar is of tag 388. Nothing for the same avatar twice. The game ids
// are packed without making their keys global.
void cursorMarkerNetSyncSend2xAvatar(cursorInst_s* cursor, avatarInst_s* first, avatarInst_s* second, uint32_t value) {
  if (first == second) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(first), 0u, 0u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(second), kGameIdBits, 0u);
  uint32_t bits = net::netPackCommonCompressSessionKeyTo(buffer, static_cast<uint8_t>(cursor->sessionKey), kGameIdBits * 2) + kGameIdBits * 2;
  // Retail reads a missing first avatar's tag from guest address 132 (zero, so no value).
  if (first != nullptr && first->_pinata.tag == kTagWithValue) {
    const netPackInst_s* valuePack = PinataPack(kTwoAvatarValuePack);
    PackWord(valuePack, buffer, value, bits);
    bits += FirstEntryBits(valuePack);
  }
  SendToHost(kMsgTwoAvatars, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D1B30, cursorMarkerNetSyncSend2xAvatar);

// cursorMarkerNetSyncSendAvatarAndPos(cursor, avatar, pos): an avatar's game id, a position in its scene and the
// cursor's session key sent to the host (119), at the bits of the common avatar and position pack.
void cursorMarkerNetSyncSendAvatarAndPos(cursorInst_s* cursor, avatarInst_s* avatar, const ml::mlVec* pos) {
  uint8_t* buffer = GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0u, 0u);
  ml::mlNetPosCompressTo(buffer, pos, AvatarPosBit(), avatar->scene, 0);
  const uint32_t at = AvatarPosEndBit();
  const uint32_t key = KeyWord(cursor->sessionKey);
  CompressTo(KeyPack(), buffer, &key, 0u, at);
  SendToHost(kMsgAvatarAndPos, buffer, FirstEntryBits(KeyPack()) + at);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D1C78, cursorMarkerNetSyncSendAvatarAndPos);

// cursorMarkerNetSyncSendRecoil(marker, recoil): the marker's cursor and the recoil flag sent to every member (263),
// when the cursor is in the active scene.
void cursorMarkerNetSyncSendRecoil(cursorMarker_s* marker, uint32_t recoil) {
  if (!InActiveScene(marker->cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, marker->cursor);
  const uint32_t total = PackBool(buffer, recoil, bits) + bits;
  SendToMembers(kMsgRecoil, buffer, total);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D1DA8, cursorMarkerNetSyncSendRecoil);

// cursorMarkerNetSyncHandleMarkerReset(marker, buffer, offset): the marker's path object freed; with the flag read set,
// the cursor's tool closed and the cursor back in mode 2 (unless its tool is the cursor tool at level 1); the marker in
// its default mode (Tutorial while the tutorial holds the cursor frozen, else Combined), and its targets refreshed.
void cursorMarkerNetSyncHandleMarkerReset(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset) {
  uint32_t reset = 0;
  scene::scenePathObject_s* path = marker->pathObject;
  if (path != nullptr) {
    path->avatar = nullptr;
    scene::scenePathObjectFree(marker->pathObject);
    marker->pathObject = nullptr;
  }
  UnpackBool(buffer, &reset, offset);
  if (reset != 0) {
    cursorInst_s* cursor = marker->cursor;
    cursorTool_s* tool = cursor->tool;
    if (tool == nullptr || tool->type != kCursorToolCursor || tool->level != kKeptToolLevel) {
      cursor->nextKind = kResetNextKind;
      cursor->nextSub = kResetNextSub;
      if (tool != nullptr) {
        cursorToolKill(&cursor->tool, 1u);
        cursor_meSetCursorMode(cursor, kCursorModeClosed, 0u);
      }
      cursor_meSetCursorMode(cursor, kCursorModeReset, 0u);
    }
  }
  cursorMarkerSetMarkerMode(marker, marker_util::DefaultMode(), kSetModeRecoil);
  cursorTarget_s* targets = marker->cursor->target;
  meFillTargetInfoStructureEx(targets, targets->info.avatar, &targets->info.pos, 1u, 1u);
}
DETIP_NATIVE(sub_822D1F48, cursorMarkerNetSyncHandleMarkerReset);

// cursorMarkerNetSyncSendSelectRequest(cursor, kind): the host asked to let the cursor select its head target (264),
// unless the marker is busy; the marker waits for the reply (kinds 1 and 17 without a timeout) and keeps the kind (1 as
// 4, 17 as 5, any other as 0) and the target's game id.
void cursorMarkerNetSyncSendSelectRequest(cursorInst_s* cursor, int32_t kind) {
  cursorMarker_s* marker = cursor->marker;
  cursorTarget_s* targets = cursor->target;
  if (marker->busy != 0) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, cursor);
  const obj::gameIdComplete_s* gameId = GameIdOf(targets->info.avatar);
  PackGameId(buffer, gameId, bits);
  const bool quick = kind == kSelectKindFirst || kind == kSelectKindSecond;
  cursorMarkerSetWaitingForLiveReply(marker, 1u, quick ? 0u : 1u);
  marker->request.kind = kind == kSelectKindFirst ? kRequestKindSelectFirst : (kind == kSelectKindSecond ? kRequestKindSelectSecond : 0u);
  marker->request.gameId = *gameId;
  SendToHost(kMsgSelectRequest, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D2060, cursorMarkerNetSyncSendSelectRequest);

// cursorMarkerNetSyncHandleSelectRequest(cursor, buffer, offset): the host's answer to a select request: granted when
// the avatar exists, the requesting player has permissions, the avatar is not being deleted, not ignored, not directed
// by a cursor and open to interaction, and then put at the head of the cursor's scene's first ignore list. The answer
// goes back to the requesting box (265) in the received buffer; a pinata asked for is directed by the marker and closed
// to interaction.
void cursorMarkerNetSyncHandleSelectRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  bool granted = false;
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  if (avatar != nullptr) {
    player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
    if (player != nullptr && player->permissions != 0 && !avatar::IsBeingDeleted(avatar)) {
      const uint32_t ignoreType = static_cast<uint32_t>(cursor->couch);
      granted = cursorMainIsAvatarInIgnoreList(util::SceneCursors(cursor->base.scene), avatar, ignoreType) == 0;
      if (granted) {
        if (cursorMainGetCursorDirectingActor(avatar) != nullptr || pinataobj::pinataobjGetInteractionPossible(avatar) == 0 || avatar::IsBeingDeleted(avatar)) {
          granted = false;
        } else {
          // The original passes a fourth word, 0, which the native definition does not take.
          cursorTargetListAddAvatarToHead(SceneIgnoreList(cursor->base.scene), avatar, cursor);
        }
      }
    }
  }
  SendGrantReply(cursor, buffer, granted, kMsgSelectReply);
  if (avatar != nullptr && TagClassOf(avatar) == kClassPinata) {
    cursor->marker->directed = avatar;
    pinataobj::pinataobjSetInteractionPossible(avatar, 0u);
  }
}
DETIP_NATIVE(sub_822D2208, cursorMarkerNetSyncHandleSelectRequest);

// cursorMarkerNetSyncSendMarkerMode(marker): the marker's mode sent to the session (267) by the box owning its cursor,
// when the cursor is in the active scene.
void cursorMarkerNetSyncSendMarkerMode(cursorMarker_s* marker) {
  cursorInst_s* cursor = marker->cursor;
  if (!util::IsLocal(cursor) || !InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, marker->cursor);
  const netPackInst_s* modePack = cursorMarkerNetSyncGetModePack();
  CompressTo(modePack, buffer, &marker->mode, 0u, bits);
  SendToSession(kMsgMarkerMode, buffer, PackBits(modePack) + bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D2470, cursorMarkerNetSyncSendMarkerMode);

// cursorMarkerNetSyncSendRotateItem(marker): the marker's cursor sent to every member (268, on channel 0), when the
// cursor is in the active scene.
void cursorMarkerNetSyncSendRotateItem(cursorMarker_s* marker) {
  if (!InActiveScene(marker->cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, marker->cursor);
  SendToMembers(kMsgRotateItem, buffer, bits, kRotateChannel);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D2590, cursorMarkerNetSyncSendRotateItem);

// cursorMarkerNetSyncSendSelect(cursor, avatar): the cursor and the avatar it selected sent to every member (266), when
// the cursor is in the active scene.
void cursorMarkerNetSyncSendSelect(cursorInst_s* cursor, avatarInst_s* avatar) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, cursor);
  PackGameId(buffer, GameIdOf(avatar), bits);
  SendToMembers(kMsgSelect, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D2718, cursorMarkerNetSyncSendSelect);

// cursorMarkerNetSyncHandleSelect(cursor, buffer, offset): another box's cursor selected an avatar: the cursor moved
// over it (at the cursor's own height), the avatar made its target and the marker put in the mode of its class (13 for
// a pinata, 19 for a crate, else 4).
void cursorMarkerNetSyncHandleSelect(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  if (avatar == nullptr) {
    return;
  }
  ml::mlVec pos{};
  ml::mlVec avatarPos{};
  pos.y = cursor->position.y;
  avatar::avatarPosGet(avatar, &avatarPos);
  pos.x = avatarPos.x;
  pos.z = avatarPos.z;
  cursorInstSetPosAndRot(cursor, &pos, nullptr, 0u);
  cursorTarget_s* targets = cursor->target;
  if (targets == nullptr) {
    return;
  }
  meFillTargetInfoStructureEx(targets, avatar, nullptr, 0u, 1u);
  const int32_t tagClass = TagClassOf(avatar);
  const int32_t mode = tagClass == kClassPinata ? kMarkerModePackCrate : (tagClass == kClassCrate ? kMarkerModeStore : kMarkerModeOuter);
  cursorMarkerSetMarkerMode(cursor->marker, static_cast<uint32_t>(mode), 0u);
}
DETIP_NATIVE(sub_822D28B8, cursorMarkerNetSyncHandleSelect);

// meSendPickUpRequest(cursor, avatar): the host asked to let the cursor pick the avatar up (272), unless the marker is
// busy; the marker waits for the reply.
void meSendPickUpRequest(cursorInst_s* cursor, avatarInst_s* avatar) {
  cursorMarker_s* marker = cursor->marker;
  if (marker->busy != 0) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, cursor);
  PackGameId(buffer, GameIdOf(avatar), bits);
  cursorMarkerSetWaitingForLiveReply(marker, 1u, 1u);
  SendToHost(kMsgPickUpRequest, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D2A38, meSendPickUpRequest);

// cursorMarkerNetSyncHandlePickUpRequest(cursor, buffer, offset): the host's answer to a pick up request: granted when
// the avatar exists, is not ignored, can be picked up by the requesting player, is carried by no cursor and its juice is
// owned by nobody; then the marker carries it and it heads the cursor's scene's first ignore list. The answer goes back
// to the requesting box (273). Retail quirk: the juice's property bits only refuse it when the player has permissions
// and the avatar is not being deleted (the original ands the properties with that test).
void cursorMarkerNetSyncHandlePickUpRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  bool granted = false;
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  if (avatar != nullptr) {
    const uint32_t user = static_cast<uint8_t>(cursor->playerKey);
    player::playerInst_s* player = player::playerInstGetFromKey(user);
    const uint32_t ignoreType = static_cast<uint32_t>(cursor->couch);
    if (cursorMainIsAvatarInIgnoreList(util::SceneCursors(cursor->base.scene), avatar, ignoreType) == 0) {
      player::playerInst_s* asker = player::playerInstGetFromKey(user);
      if (support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityPickUp, ignoreType, asker) != 0 && cursorMainGetCursorCarryingAvatar(avatar) == nullptr) {
        pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
        if (juice != nullptr && juice->owner == 0) {
          const uint32_t ready = (player != nullptr && player->permissions != 0 && !avatar::IsBeingDeleted(avatar)) ? 1u : 0u;
          if ((juice->props & ready) == 0) {
            cursorMarkerCarry(cursor->marker, avatar, 0u, 0u, 0u);
            // The original passes a fourth word, 0, which the native definition does not take.
            cursorTargetListAddAvatarToHead(SceneIgnoreList(cursor->base.scene), avatar, cursor);
            granted = true;
          }
        }
      }
    }
  }
  SendGrantReply(cursor, buffer, granted, kMsgPickUpReply);
}
DETIP_NATIVE(sub_822D2B48, cursorMarkerNetSyncHandlePickUpRequest);

// ---------------------------------------------------------------------------------------------------------------------
// Picking up and dropping
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerNetSyncSendPickUp(cursor, avatar, flag): the cursor, the flag and the avatar it picked up sent to every
// member (274), when the cursor is in the active scene.
void cursorMarkerNetSyncSendPickUp(cursorInst_s* cursor, avatarInst_s* avatar, uint32_t flag) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursor(buffer, cursor);
  bits += PackBool(buffer, flag, bits);
  PackGameId(buffer, GameIdOf(avatar), bits);
  SendToMembers(kMsgPickUp, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D2DD8, cursorMarkerNetSyncSendPickUp);

// cursorMarkerNetSyncSendDrop(cursor, avatar, flag): the drop sent to every member (275), when the cursor is in the
// active scene: the cursor and its position, the flag, the dropped avatar's game id (when there is one), whether the
// marker delivers a crate, a home's parts, and the avatar's yaw when it has lamps or the flag is set.
void cursorMarkerNetSyncSendDrop(cursorInst_s* cursor, avatarInst_s* avatar, uint32_t a) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursor(buffer, cursor);
  ml::mlNetPosXZCompressTo(buffer, &cursor->position, bits, cursor->base.scene, 0);
  bits += kPosXZBits;
  bits += PackBool(buffer, a, bits);
  bits += PackBool(buffer, avatar != nullptr ? 1u : 0u, bits);
  if (avatar != nullptr) {
    PackGameId(buffer, GameIdOf(avatar), bits);
    bits += kGameIdBits;
  }
  const uint32_t intoCrate = cursor->marker->mode == kMarkerModeDeliverCrate ? 1u : 0u;
  bits += PackBool(buffer, intoCrate, bits);
  if (avatar != nullptr) {
    if (TagClassOf(avatar) == kClassHome) {
      const entity::entityAvatarPinataHomeInst_s* home = entity::HomeOf(avatar);
      const netPackInst_s* countPack = PinataPack(kHomePartCountPack);
      const netPackInst_s* partPack = PinataPack(kHomePartPack);
      PackWord(countPack, buffer, home->vertexPathAStarNumIndices, bits);
      bits += PackBits(countPack);
      for (uint32_t part = 0; part < home->vertexPathAStarNumIndices; ++part) {
        PackWord(partPack, buffer, static_cast<uint32_t>(home->vertexPathAStarIndices[part]), bits);
        bits += PackBits(partPack);
      }
    }
    if (support::supportPinataTagGetNumberOfLamps(avatar->_pinata.tag) != 0 || a != 0) {
      ml::mlRot_s pyr{};
      avatar::avatarRotGetPYR(avatar, &pyr);
      bits += ml::mlNetRotCompressYawTo(buffer, pyr.y, bits);
    }
  }
  SendToMembers(kMsgDrop, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D3068, cursorMarkerNetSyncSendDrop);

// cursorMarkerNetSyncHandleDrop(marker, buffer, offset): another box's drop: the cursor moved to the position it was
// dropped at (at its own height); the avatar, when it is the one the marker carries, put at the cursor (with a home's
// parts and its yaw read back) and the marker drops it (as a delivered crate, an unpacked avatar or a plain drop). A
// home's target group is updated. Returns 0x140A05 for an avatar out of the scene, else 0.
uint32_t cursorMarkerNetSyncHandleDrop(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset) {
  uint32_t unpacked = 0;
  uint32_t delivered = 0;
  uint32_t hasAvatar = 0;
  obj::gameIdComplete_s gameId{};
  avatarInst_s* avatar = nullptr;
  bool homeParts = false;
  cursorInst_s* cursor = marker->cursor;
  if (cursor != nullptr) {
    MoveCursorToSentPos(cursor, buffer, offset, 0u);
  }
  uint32_t bit = offset + kPosXZBits;
  bit += UnpackBool(buffer, &unpacked, bit);
  bit += UnpackBool(buffer, &hasAvatar, bit);
  if (hasAvatar != 0) {
    UnpackGameId(buffer, &gameId, bit);
    bit += kGameIdBits;
    avatar = FindOwner(&gameId);
    if (avatar != nullptr && avatar != cursorMarkerGetPickedUp(marker)) {
      return 0;
    }
  }
  bit += UnpackBool(buffer, &delivered, bit);
  const int32_t isUnpacked = static_cast<int32_t>(unpacked);
  if (avatar != nullptr) {
    if (avatar->scene == nullptr) {
      return kErrorNotInScene;
    }
    const cursorInst_s* owner = marker->cursor;
    ml::mlVec pos{};
    avatar::avatarPosGet(avatar, &pos);
    pos.x = owner->position.x;
    pos.z = owner->position.z;
    avatar::avatarPosSet(avatar, &pos);
    if (TagClassOf(avatar) == kClassHome) {
      entity::entityAvatarPinataHomeInst_s* home = entity::HomeOf(avatar);
      const netPackInst_s* countPack = PinataPack(kHomePartCountPack);
      const netPackInst_s* partPack = PinataPack(kHomePartPack);
      CompressFrom(countPack, buffer, &home->vertexPathAStarNumIndices, 0u, bit);
      bit += PackBits(countPack);
      // The count read is trusted as the original trusts it (ten parts at most).
      for (uint32_t part = 0; part < home->vertexPathAStarNumIndices; ++part) {
        CompressFrom(partPack, buffer, &home->vertexPathAStarIndices[part], 0u, bit);
        bit += PackBits(partPack);
      }
      homeParts = true;
    }
    if (support::supportPinataTagGetNumberOfLamps(avatar->_pinata.tag) != 0 || isUnpacked != 0) {
      ml::mlRot_s pyr{};
      pyr.p = 0.0f;
      CompressFrom(online::mlNetRotGetYawPack(), buffer, &pyr.y, 0u, bit);
      avatar::avatarRotSetPYR(avatar, &pyr);
    }
    avatar::avatarMtxBuild(avatar);
  }
  if (delivered != 0) {
    cursorMarkerDropDeliveredCrate(marker);
  } else if (isUnpacked != 0) {
    cursorMarkerCrateDropUnpackedAvatar(marker, avatar);
  } else {
    cursorMarkerDrop(marker, 1u);
  }
  if (homeParts) {
    support::supportPinataTargetHandle_s group = *pinataavatar::pinataavatarInstGetTargetGroup(avatar);
    support::supportPinataTargetUpdateGroup(&avatar->scene->game->targets, &group, 1u);
  }
  return 0;
}
DETIP_NATIVE(sub_822D3358, cursorMarkerNetSyncHandleDrop);

// ---------------------------------------------------------------------------------------------------------------------
// Planting seeds and packing crates
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerNetSyncSendAck(cursor): the cursor's session key sent back to its box (295): its request is answered.
void cursorMarkerNetSyncSendAck(cursorInst_s* cursor) {
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursorKey(buffer, cursor);
  SendToMember(cursor->sessionKey, kMsgAck, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D67C0, cursorMarkerNetSyncSendAck);

// cursorMarkerNetSyncSendPlantSeedRequest(cursor, target, flag): the host asked to let the cursor plant its seed (276),
// unless the marker is busy: the flag and either the seed hole's game id (a target of class 29) or the cursor's
// position. The marker then waits for the reply.
void cursorMarkerNetSyncSendPlantSeedRequest(cursorInst_s* cursor, avatarInst_s* target, uint32_t flag) {
  cursorMarker_s* marker = cursor->marker;
  if (marker->busy != 0) {
    return;
  }
  const bool onTarget = target != nullptr && TagClassOf(target) == kClassSeedHole;
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursor(buffer, cursor);
  bits += PackBool(buffer, flag, bits);
  bits += PackBool(buffer, onTarget ? 1u : 0u, bits);
  if (onTarget) {
    PackGameId(buffer, GameIdOf(target), bits);
    bits += kGameIdBits;
  } else {
    ml::mlNetPosXZCompressTo(buffer, &cursor->position, bits, cursor->base.scene, 0);
    bits += kPosXZBits;
  }
  SendToHost(kMsgPlantSeedRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
  cursorMarkerSetWaitingForLiveReply(marker, 1u, 1u);
}
DETIP_NATIVE(sub_822D3600, cursorMarkerNetSyncSendPlantSeedRequest);

// cursorMarkerNetSyncSendPlantSeed(cursor, seed, target): a seed planted (on a target when there is one) sent to every
// member (278) under the cursor's session key.
void cursorMarkerNetSyncSendPlantSeed(cursorInst_s* cursor, avatarInst_s* seed, avatarInst_s* target) {
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(buffer, cursor);
  PackGameId(buffer, GameIdOf(seed), bits);
  bits += kGameIdBits;
  bits += PackFlag(buffer, target != nullptr, bits);
  if (target != nullptr) {
    PackGameId(buffer, GameIdOf(target), bits);
    bits += kGameIdBits;
  }
  SendToMembers(kMsgPlantSeed, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D38D0, cursorMarkerNetSyncSendPlantSeed);

// cursorMarkerNetSyncHandlePlantSeedRequest(cursor, buffer, offset): the host's answer to a plant request: the seed the
// marker's active token picks up planted in the seed hole read (a usable one of class 29), or where the cursor is moved
// to when the seed can be planted there. A plant that goes ahead is sent to every member and the marker recoils unless
// the flag is set; any other answer is an ack. Retail reads the active token's juice without testing the token (guest
// address 120, zero); a missing token plants nothing here.
void cursorMarkerNetSyncHandlePlantSeedRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  uint32_t onTarget = 0;
  obj::gameIdComplete_s gameId{};
  avatarInst_s* target = nullptr;
  avatarInst_s* seed = nullptr;
  cursorMarker_s* marker = cursor->marker;
  if (marker != nullptr) {
    avatarInst_s* token = cursorMarkerGetActiveToken(marker);
    pinatajuice::pinatajuiceInst_s* juice = token != nullptr ? pinatajuice::JuiceOf(token) : nullptr;
    if (juice != nullptr) {
      seed = pinatajuice::pinatajuiceGetPickingUp(juice);
    }
  }
  uint32_t bit = offset;
  bit += UnpackBool(buffer, &flag, bit);
  bit += UnpackBool(buffer, &onTarget, bit);
  bool planted = false;
  if (seed != nullptr && seed->scene != nullptr) {
    if (onTarget != 0) {
      UnpackGameId(buffer, &gameId, bit);
      target = FindOwner(&gameId);
      planted = target != nullptr && TagClassOf(target) == kClassSeedHole && entity::SeedHoleOf(target)->usable != 0;
    } else {
      _cursorMarkerNetSyncSetUpdatedCursorPositionFromTheStuffThatsInTheLiveMessageWillYou(cursor, buffer, bit, 0u);
      planted = entity::entityAvatarPinataSeedCanBePlanted(seed, seed->scene) != 0;
    }
  }
  if (!planted) {
    cursorMarkerNetSyncSendAck(cursor);
    return;
  }
  const uint32_t remote = flag;
  if (remote == 0) {
    cursorMarkerNetSyncSendPlantSeed(cursor, seed, target);
  }
  cursorMarkerPlantAvatar(cursor->marker, seed, target, remote);
  if (remote == 0) {
    cursorMarkerRecoil(cursor->marker, 0u, 0u);
  }
}
DETIP_NATIVE(sub_822D3778, cursorMarkerNetSyncHandlePlantSeedRequest);

// cursorMarkerNetSyncHandlePlantSeed(cursor, buffer, offset): another box planted a seed: when the cursor carries it,
// the marker plants it (in the target read, when there is one); the marker recoils, and stops waiting when the
// cursor's user is local to the current session.
void cursorMarkerNetSyncHandlePlantSeed(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t onTarget = 0;
  obj::gameIdComplete_s gameId{};
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* seed = FindOwner(&gameId);
  const uint32_t bit = offset + kGameIdBits;
  const uint32_t targetBit = UnpackBool(buffer, &onTarget, bit) + bit;
  avatarInst_s* target = nullptr;
  if (onTarget != 0) {
    UnpackGameId(buffer, &gameId, targetBit);
    target = FindOwner(&gameId);
  }
  if (seed != nullptr && cursorMainGetCursorCarryingAvatar(seed) == cursor) {
    cursorMarkerPlantAvatar(cursor->marker, seed, target, 0u);
  }
  cursorMarkerRecoil(cursor->marker, 0u, 0u);
  if (live::liveSessionInstIsUserLocal(kCurrentSession, static_cast<uint8_t>(cursor->sessionKey)) != 0) {
    cursorMarkerSetWaitingForLiveReply(cursor->marker, 0u, 0u);
  }
}
DETIP_NATIVE(sub_822D3AB0, cursorMarkerNetSyncHandlePlantSeed);

// cursorMarkerNetSyncSendPackIntoCrateRequest(marker, item, crate): the host asked to pack the item into the crate
// (279).
void cursorMarkerNetSyncSendPackIntoCrateRequest(cursorMarker_s* marker, avatarInst_s* item, avatarInst_s* crate) {
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(buffer, marker->cursor);
  PackGameId(buffer, GameIdOf(item), bits);
  bits += kGameIdBits;
  PackGameId(buffer, GameIdOf(crate), bits);
  SendToHost(kMsgPackIntoCrateRequest, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D3BA8, cursorMarkerNetSyncSendPackIntoCrateRequest);

// cursorMarkerNetSyncHandlePackIntoCrateRequest(cursor, buffer, offset): the host packs the item into the crate: into a
// crate of tag 173 ready to send, or into another crate that can take an item owned by nobody from the requesting
// player. Always answered with an ack.
void cursorMarkerNetSyncHandlePackIntoCrateRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s itemId{};
  obj::gameIdComplete_s crateId{};
  UnpackGameId(buffer, &itemId, offset);
  avatarInst_s* item = FindOwner(&itemId);
  UnpackGameId(buffer, &crateId, offset + kGameIdBits);
  avatarInst_s* crate = FindOwner(&crateId);
  if (crate != nullptr) {
    bool add = false;
    if (crate->_pinata.tag == kTagCrate) {
      add = entity::CrateOf(crate)->mode == kCrateModeReadyToSend;
    } else if (item != nullptr) {
      pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(item);
      if (juice != nullptr && juice->owner == 0 && (juice->props & kPackablePropsMask) == 0) {
        player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
        add = support::supportPinataMsg_Send_AbilityQuery(crate, kAbilityPackIntoCrate, static_cast<uint32_t>(cursor->couch), player) != 0;
      }
    }
    if (add) {
      entity::entityAvatarPinataCrateStorageAdd(crate, item, nullptr, cursor);
    }
  }
  cursorMarkerNetSyncSendAck(cursor);
}
DETIP_NATIVE(sub_822D3CD8, cursorMarkerNetSyncHandlePackIntoCrateRequest);

// cursorMarkerNetSyncRequestUndoPacking(marker, item): the host asked to take the item back out of its crate (280).
void cursorMarkerNetSyncRequestUndoPacking(cursorMarker_s* marker, avatarInst_s* item) {
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursorKey(buffer, marker->cursor);
  PackGameId(buffer, GameIdOf(item), bits);
  SendToHost(kMsgUndoPackingRequest, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D3DD8, cursorMarkerNetSyncRequestUndoPacking);

// cursorMarkerNetSyncRequestStartUnpackCrate(marker, crate): the cursor keeps the crate and the host is asked to unpack
// it (284); the marker waits for the reply and the cursor's unpacking starts.
void cursorMarkerNetSyncRequestStartUnpackCrate(cursorMarker_s* marker, avatarInst_s* crate) {
  uint8_t* buffer = GetDataBuffer(0u);
  marker->cursor->crate = crate;
  const uint32_t bits = PackCursorKey(buffer, marker->cursor);
  PackGameId(buffer, GameIdOf(crate), bits);
  SendToHost(kMsgUnpackCrateRequest, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
  cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
  StartUnpacking(marker->cursor);
}
DETIP_NATIVE(sub_822D3EE8, cursorMarkerNetSyncRequestStartUnpackCrate);

// ---------------------------------------------------------------------------------------------------------------------
// Unpacking crates and placing avatars
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerNetSyncHandleUnpackCrateRequest(sender, cursor, buffer, offset): the host unpacks the crate read when the
// requesting player may and it is open to interaction; the cursor keeps a crate that unpacked. The answer goes back to
// the sender (285): whether there is a crate and its game id, whether it was empty and its cash, and whether it
// unpacked. A crate that was empty has finished unpacking. The parent the unpack's cash scene opens over is the
// marker's first token (stage 1 calls it the marker's garden).
void cursorMarkerNetSyncHandleUnpackCrateRequest(online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  cursorMarker_s* marker = cursor->marker;
  uint32_t cash = 0;
  uint32_t unpacked = 0;
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* crate = FindOwner(&gameId);
  if (crate != nullptr) {
    player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
    if (support::supportPinataMsg_Send_AbilityQuery(crate, kAbilityUnpack, static_cast<uint32_t>(cursor->couch), player) != 0 && pinataobj::pinataobjGetInteractionPossible(crate) != 0) {
      // The unpack's empty flag: an empty crate cashes its cash in, which the answer carries.
      unpacked = entity::entityAvatarPinataCrateStorageTryUnpack(crate, marker->tokens[kMarkerTokenFirst].get(), 0u, &cash, static_cast<uint8_t>(cursor->sessionKey));
      if (unpacked != 0) {
        cursor->crate = crate;
      }
    }
  }
  uint8_t* reply = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(reply, marker->cursor);
  bits += PackFlag(reply, crate != nullptr, bits);
  if (crate != nullptr) {
    PackGameId(reply, GameIdOf(crate), bits);
    bits += kGameIdBits;
  }
  bits += PackFlag(reply, cash != 0, bits);
  if (cash != 0) {
    const netPackInst_s* moneyPack = entity::entityAvatarPinataCrateGetMoneyPack();
    CompressTo(moneyPack, reply, &entity::CrateOf(crate)->cash, 0u, bits);
    bits += PackBits(moneyPack);
  }
  const uint32_t lastBits = PackFlag(reply, unpacked != 0, bits);
  SendToMember(online::liveSessionUserGetBoxKey(sender), kMsgUnpackCrateReply, reply, lastBits + bits);
  ReleaseDataBuffer(reply);
  if (cash != 0) {
    entity::entityAvatarPinataCrateInstFinishedUnpack(crate);
  }
}
DETIP_NATIVE(sub_822D4038, cursorMarkerNetSyncHandleUnpackCrateRequest);

// cursorMarkerNetSyncHandleUnpackCrateReply(cursor, buffer, offset) (name proposed): the host's answer to an unpack
// request: the marker stops waiting and the cursor's unpacking ends; an unpacked crate is kept by the cursor and its
// marker selects a target, else the cash an empty crate held is opened in the scene (over the marker's first token,
// from the crate's sender).
void cursorMarkerNetSyncHandleUnpackCrateReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t cash = 0;
  uint32_t flag = 0;
  obj::gameIdComplete_s gameId{};
  avatarInst_s* crate = nullptr;
  uint32_t bit = offset;
  bit += UnpackBool(buffer, &flag, bit);
  if (flag != 0) {
    UnpackGameId(buffer, &gameId, bit);
    crate = FindOwner(&gameId);
    bit += kGameIdBits;
  }
  bit += UnpackBool(buffer, &flag, bit);
  const int32_t hasCash = static_cast<int32_t>(flag);
  if (hasCash != 0) {
    const netPackInst_s* moneyPack = entity::entityAvatarPinataCrateGetMoneyPack();
    CompressFrom(moneyPack, buffer, &cash, 0u, bit);
    bit += PackBits(moneyPack);
  }
  UnpackBool(buffer, &flag, bit);
  cursorMarker_s* marker = cursor->marker;
  cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
  EndUnpacking(marker->cursor);
  if (flag != 0 && crate != nullptr) {
    _cursorMarkerSelectTarget(marker);
    marker->cursor->crate = crate;
    return;
  }
  if (hasCash != 0 && crate != nullptr) {
    support::meOpenCrateCashInScene(cash, marker->tokens[kMarkerTokenFirst].get(), entity::CrateOf(crate)->from);
  }
}
DETIP_NATIVE(sub_822D4338, cursorMarkerNetSyncHandleUnpackCrateReply);

// cursorMarkerNetSyncRequestPlaceAvatar(marker, avatar) (name proposed): the host asked to place the avatar where it is
// (281): the cursor's session key, the avatar's game id, its position in the active scene and its yaw.
void cursorMarkerNetSyncRequestPlaceAvatar(cursorMarker_s* marker, avatarInst_s* avatar) {
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(buffer, marker->cursor);
  PackGameId(buffer, GameIdOf(avatar), bits);
  bits += kGameIdBits;
  bits += ml::mlNetPosXZCompressTo(buffer, &avatar->position, bits, ActiveScene(), 1);
  ml::mlRot_s pyr{};
  avatar::avatarRotGetPYR(avatar, &pyr);
  bits += ml::mlNetRotCompressYawTo(buffer, pyr.y, bits);
  SendToHost(kMsgPlaceRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D4488, cursorMarkerNetSyncRequestPlaceAvatar);

// cursorMarkerNetSyncHandlePlaceAvatarRequest(marker, buffer, offset) (name proposed): the host places the avatar at the
// position and yaw read, moves the marker there and asks whether the avatar can be placed in its scene; a placed avatar
// is dropped by the marker. The answer goes back to the requesting box (282) with the avatar's game id when it was
// placed.
void cursorMarkerNetSyncHandlePlaceAvatarRequest(cursorMarker_s* marker, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  uint32_t first = 0;
  uint32_t second = 0;
  uint32_t placed = 0;
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  const uint32_t bit = offset + kGameIdBits;
  if (avatar != nullptr && avatar->scene != nullptr) {
    ml::mlVec pos{};
    ml::mlRot_s pyr{};
    ml::mlVec placedPos{};
    avatar::avatarPosGet(avatar, &pos);
    avatar::avatarRotGetPYR(avatar, &pyr);
    const uint32_t yawBit = ml::mlNetPosXZCompressFrom(buffer, &placedPos, bit, ActiveScene(), 1) + bit;
    CompressFrom(online::mlNetRotGetYawPack(), buffer, &pyr.y, 0u, yawBit);
    pos.x = placedPos.x;
    pos.z = placedPos.z;
    avatar::avatarPosSet(avatar, &pos);
    avatar::avatarRotSetPYR(avatar, &pyr);
    avatar::avatarMtxBuild(avatar);
    cursorMarkerSetPosRot(marker, &placedPos, &pyr);
    placed = support::supportPinataMsg_Send_CanBePlaced(avatar, avatar->scene, &first, &second, 1u, nullptr, nullptr, 0u);
    if (placed != 0) {
      cursorMarkerCrateDropCarried(marker, avatar, 1u);
    }
  }
  uint8_t* reply = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(reply, marker->cursor);
  bits += PackFlag(reply, placed != 0, bits);
  if (placed != 0) {
    PackGameId(reply, GameIdOf(avatar), bits);
    bits += kGameIdBits;
  }
  SendToMember(marker->cursor->sessionKey, kMsgPlaceReply, reply, bits);
  ReleaseDataBuffer(reply);
}
DETIP_NATIVE(sub_822D4608, cursorMarkerNetSyncHandlePlaceAvatarRequest);

// ---------------------------------------------------------------------------------------------------------------------
// Taking items out of a crate
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerNetSyncRequestUnpackItem(marker, crate, index) (name proposed): the host asked to take item `index` out of
// the crate (286): the crate, the game id the cursor waits for (or none), the cursor's position, the index and the
// marker's and the crate's counts. The cursor keeps the crate and forgets what it waited for; with an index the marker
// waits for the reply and the cursor's unpacking starts.
void cursorMarkerNetSyncRequestUnpackItem(cursorMarker_s* marker, avatarInst_s* crate, int32_t index) {
  const uint32_t indexWord = static_cast<uint32_t>(index);
  uint8_t* buffer = GetDataBuffer(0u);
  cursorInst_s* cursor = marker->cursor;
  const ml::mlVec pos = cursor->position;
  app::appScene_s* scene = cursor->base.scene;
  const obj::gameIdComplete_s gameId = WaitingGameId(cursor);
  cursor->crate = crate;
  cursor->patchupData = nullptr;
  const uint32_t crateCount = CrateCount(crate);
  const netPackInst_s* wordPack = WordPack();
  uint32_t bits = PackCursorKey(buffer, marker->cursor);
  PackGameId(buffer, GameIdOf(crate), bits);
  bits += kGameIdBits;
  bits += net::netPackCommonAvatarTo(buffer, &gameId, bits, 1u);
  bits += ml::mlNetPosCompressTo(buffer, &pos, bits, scene, 0);
  PackWord(wordPack, buffer, indexWord, bits);
  bits += PackBits(wordPack);
  CompressTo(wordPack, buffer, &marker->shopCount, 0u, bits);
  bits += PackBits(wordPack);
  PackWord(wordPack, buffer, crateCount, bits);
  SendToHost(kMsgUnpackItemRequest, buffer, PackBits(wordPack) + bits);
  ReleaseDataBuffer(buffer);
  if (index == kNoIndex) {
    return;
  }
  cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
  StartUnpacking(marker->cursor);
}
DETIP_NATIVE(sub_822D48F0, cursorMarkerNetSyncRequestUnpackItem);

// cursorMarkerNetSyncHandleUnpackItemRequest(sender, cursor, buffer, offset) (name proposed): the host takes the item
// out of the crate: the cursor moved to the position read and, for an index, the item made from the crate's storage,
// picked up by the marker's carrier token, carried (UnpackCrate) at the head of the scene's first ignore list and owned
// by the cursor. The answer goes back to the sender (287): the crate and the item's game id when one was made. Retail
// quirks: the game id the requester waits for is looked up and the result dropped, and the crate's count sent is read
// into a local nothing reads.
void cursorMarkerNetSyncHandleUnpackItemRequest(online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t index = 0;
  uint32_t crateCount = 0;
  obj::gameIdComplete_s crateId{};
  obj::gameIdComplete_s waitingId{};
  ml::mlVec pos{};
  app::appScene_s* scene = cursor->base.scene;
  const netPackInst_s* wordPack = WordPack();
  UnpackGameId(buffer, &crateId, offset);
  avatarInst_s* crate = FindOwner(&crateId);
  uint32_t bit = offset + kGameIdBits;
  bit += net::netPackCommonAvatarFrom(buffer, &waitingId, bit, 1u);
  bit += ml::mlNetPosCompressFrom(buffer, &pos, bit, scene, 0);
  CompressFrom(wordPack, buffer, &index, 0u, bit);
  bit += PackBits(wordPack);
  CompressFrom(wordPack, buffer, &cursor->marker->shopCount, 0u, bit);
  bit += PackBits(wordPack);
  CompressFrom(wordPack, buffer, &crateCount, 0u, bit);
  cursorInstSetPosAndRot(cursor, &pos, nullptr, 0u);
  FindOwner(&waitingId);
  if (static_cast<int32_t>(index) == kNoIndex) {
    return;
  }
  cursorMarker_s* marker = cursor->marker;
  avatarInst_s* item = entity::entityAvatarPinataCrateStorageCreate(crate, index, scene, 0u);
  if (item != nullptr) {
    app::appScene_s* markerScene = marker->cursor->base.scene;
    const float pickOffset = _cursorMarkerGetPickingUpOffset(marker, item);
    support::supportPinataPickUpPickingUp(marker->tokens[kMarkerTokenCarrier], item, pickOffset, 0u);
    CarryUnpackedItem(marker, item, markerScene);
  }
  uint8_t* reply = GetDataBuffer(0u);
  uint32_t bits = PackCursor(reply, marker->cursor);
  PackGameId(reply, GameIdOf(crate), bits);
  bits += kGameIdBits;
  bits += PackBool(reply, item != nullptr ? 1u : 0u, bits);
  if (item != nullptr) {
    PackGameId(reply, GameIdOf(item), bits);
    bits += kGameIdBits;
  }
  SendToMember(online::liveSessionUserGetBoxKey(sender), kMsgUnpackItemReply, reply, bits);
  ReleaseDataBuffer(reply);
}
DETIP_NATIVE(sub_822D4B38, cursorMarkerNetSyncHandleUnpackItemRequest);

// ---------------------------------------------------------------------------------------------------------------------
// Dropping unpacked items and finishing an unpacking
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerNetSyncRequestDropUnpackedItem(cursor, item, tag, colour): the host asked to drop an unpacked accessory on
// the item (283): its tag and colour.
void cursorMarkerNetSyncRequestDropUnpackedItem(cursorInst_s* cursor, avatarInst_s* item, int32_t tag, int32_t colour) {
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  PackGameId(buffer, GameIdOf(item), keyBits);
  const netPackInst_s* tagPack = PinataPack(kCalloutTagPack);
  const netPackInst_s* colourPack = PinataPack(kAccessoryColourPack);
  uint32_t bits = keyBits + kGameIdBits;
  PackWord(tagPack, buffer, static_cast<uint32_t>(tag), bits);
  bits += FirstEntryBits(tagPack);
  PackWord(colourPack, buffer, static_cast<uint32_t>(colour), bits);
  SendToHost(kMsgDropUnpackedItemRequest, buffer, PackBits(colourPack) + bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D4F88, cursorMarkerNetSyncRequestDropUnpackedItem);

// cursorMarkerNetSyncRequestFinishUnpacking(marker, crate) (name proposed): the cursor keeps the crate and the host is
// asked to finish its unpacking (288): the crate, the game id the cursor waits for (or none) and the marker's crate
// count. The marker waits for the reply and the cursor's unpacking starts.
void cursorMarkerNetSyncRequestFinishUnpacking(cursorMarker_s* marker, avatarInst_s* crate) {
  uint8_t* buffer = GetDataBuffer(0u);
  cursorInst_s* cursor = marker->cursor;
  cursor->crate = crate;
  const obj::gameIdComplete_s gameId = WaitingGameId(cursor);
  const netPackInst_s* wordPack = WordPack();
  uint32_t bits = PackCursorKey(buffer, cursor);
  PackGameId(buffer, GameIdOf(crate), bits);
  bits += kGameIdBits;
  bits += net::netPackCommonAvatarTo(buffer, &gameId, bits, 1u);
  CompressTo(wordPack, buffer, &marker->shopCount, 0u, bits);
  SendToHost(kMsgFinishUnpackingRequest, buffer, PackBits(wordPack) + bits);
  ReleaseDataBuffer(buffer);
  cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
  StartUnpacking(cursor);
}
DETIP_NATIVE(sub_822D50F0, cursorMarkerNetSyncRequestFinishUnpacking);

// cursorMarkerNetSyncHandleFinishUnpackingRequest(sender, cursor, buffer, offset) (name proposed): the host finishes an
// unpacking: the waiting item put down and its storage undone, the unpacked items given to the garden. The answer goes
// back to the sender (289) with the crate's counts before and after; the crate's juice is marked unpacked and its
// interaction sent, the marker recoils and the cursor lets the crate go.
void cursorMarkerNetSyncHandleFinishUnpackingRequest(online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s crateId{};
  obj::gameIdComplete_s itemId{};
  cursorMarker_s* marker = cursor->marker;
  const netPackInst_s* wordPack = WordPack();
  UnpackGameId(buffer, &crateId, offset);
  avatarInst_s* crate = FindOwner(&crateId);
  const uint32_t bit = offset + kGameIdBits;
  const uint32_t itemBits = net::netPackCommonAvatarFrom(buffer, &itemId, bit, 1u);
  CompressFrom(wordPack, buffer, &marker->shopCount, 0u, itemBits + bit);
  const uint32_t before = CrateCount(crate);
  avatarInst_s* item = FindOwner(&itemId);
  if (item != nullptr) {
    // The original passes a third word, 1, which the native definition does not take.
    support::supportPinataPickUpPutMeDownBoth(item, 0u);
    entity::entityAvatarPinataCrateStorageUndo(crate, before - marker->shopCount - 1u);
  }
  cursorMarkerCrateGiveUnpackedItemsToGarden(marker, 0xFFFFFFFFu, 0xFFFFFFFFu);
  const uint32_t after = CrateCount(crate);
  uint8_t* reply = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(reply, cursor);
  PackGameId(reply, GameIdOf(crate), bits);
  bits += kGameIdBits;
  PackWord(wordPack, reply, before, bits);
  bits += PackBits(wordPack);
  PackWord(wordPack, reply, after, bits);
  SendToMember(online::liveSessionUserGetBoxKey(sender), kMsgFinishUnpackingReply, reply, PackBits(wordPack) + bits);
  ReleaseDataBuffer(reply);
  MarkJuiceUnpacked(crate);
  cursorMarkerRecoil(marker, 1u, 0u);
  marker->cursor->crate = nullptr;
}
DETIP_NATIVE(sub_822D52A0, cursorMarkerNetSyncHandleFinishUnpackingRequest);

// cursorMarkerNetSyncHandleFinishUnpackingReply(cursor, buffer, offset) (name proposed): the host finished the
// unpacking: the marker stops waiting, the cursor's unpacking ends, the unpacked items between the two counts read are
// given to the garden, the cursor lets the crate and its patch up go and the marker recoils. Retail quirk: the crate's
// game id is looked up and the result dropped.
void cursorMarkerNetSyncHandleFinishUnpackingReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t last = 0;
  uint32_t first = 0;
  obj::gameIdComplete_s crateId{};
  const netPackInst_s* wordPack = WordPack();
  UnpackGameId(buffer, &crateId, offset);
  FindOwner(&crateId);
  const uint32_t bit = offset + kGameIdBits;
  CompressFrom(wordPack, buffer, &first, 0u, bit);
  CompressFrom(wordPack, buffer, &last, 0u, PackBits(wordPack) + bit);
  cursorMarker_s* marker = cursor->marker;
  cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
  EndUnpacking(cursor);
  cursorMarkerCrateGiveUnpackedItemsToGarden(marker, first, last);
  cursor->crate = nullptr;
  cursor->patchupData = nullptr;
  cursor->patchupTask = nullptr;
  cursorMarkerRecoil(marker, 1u, 0u);
}
DETIP_NATIVE(sub_822D5570, cursorMarkerNetSyncHandleFinishUnpackingReply);

// ---------------------------------------------------------------------------------------------------------------------
// Undoing an unpacking, clearing unpacked items, the fertiliser pile, the bag and the shop
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerNetSyncRequestUndoUnpacking(marker, crate, value, other): the host asked to undo the crate's unpacking
// (290) with a value and another avatar, when there is one.
void cursorMarkerNetSyncRequestUndoUnpacking(cursorMarker_s* marker, avatarInst_s* crate, uint32_t value, avatarInst_s* other) {
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t keyBits = PackCursorKey(buffer, marker->cursor);
  PackGameId(buffer, GameIdOf(crate), keyBits);
  const netPackInst_s* valuePack = PinataPack(kToolActionValuePack);
  uint32_t bits = keyBits + kGameIdBits;
  PackWord(valuePack, buffer, value, bits);
  bits += PackBits(valuePack);
  bits += PackFlag(buffer, other != nullptr, bits);
  if (other != nullptr) {
    PackGameId(buffer, GameIdOf(other), bits);
    bits += kGameIdBits;
  }
  SendToHost(kMsgUndoUnpackRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D5650, cursorMarkerNetSyncRequestUndoUnpacking);

// cursorMarkerNetSyncHandleUndoUnpackRequest(cursor, buffer, offset): the host undoes the crate's unpacking; the item it
// gives back is carried by the marker. The answer goes back to the requesting box (291) with the item's game id when
// there is one. Retail quirk: the value sent is read into a local nothing reads.
void cursorMarkerNetSyncHandleUndoUnpackRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  uint32_t value = 0;
  obj::gameIdComplete_s crateId{};
  obj::gameIdComplete_s otherId{};
  cursorMarker_s* marker = cursor->marker;
  avatarInst_s* other = nullptr;
  avatarInst_s* item = nullptr;
  UnpackGameId(buffer, &crateId, offset);
  avatarInst_s* crate = FindOwner(&crateId);
  uint32_t bit = offset + kGameIdBits;
  const netPackInst_s* valuePack = PinataPack(kToolActionValuePack);
  CompressFrom(valuePack, buffer, &value, 0u, bit);
  bit += PackBits(valuePack);
  const uint32_t otherBit = UnpackBool(buffer, &flag, bit) + bit;
  if (flag != 0) {
    UnpackGameId(buffer, &otherId, otherBit);
    other = FindOwner(&otherId);
  }
  if (crate != nullptr) {
    item = cursorMarkerCrateUndoUnpack(marker, crate, other);
    CarryUnpackedItem(marker, item, marker->cursor->base.scene);
  }
  uint8_t* reply = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(reply, marker->cursor);
  bits += PackFlag(reply, item != nullptr, bits);
  if (item != nullptr) {
    PackGameId(reply, GameIdOf(item), bits);
    bits += kGameIdBits;
  }
  SendToMember(marker->cursor->sessionKey, kMsgUndoUnpackReply, reply, bits);
  ReleaseDataBuffer(reply);
}
DETIP_NATIVE(sub_822D57E8, cursorMarkerNetSyncHandleUndoUnpackRequest);

// cursorMarkerNetSyncRequestClearUnpacked(marker, crate) (name proposed): the host asked to clear the crate's unpacked
// items (293), with the game id of the object the cursor waits for when there is one; the marker waits for the reply.
void cursorMarkerNetSyncRequestClearUnpacked(cursorMarker_s* marker, avatarInst_s* crate) {
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursorKey(buffer, marker->cursor);
  PackGameId(buffer, GameIdOf(crate), bits);
  bits += kGameIdBits;
  const bool waiting = marker->cursor->patchupData != nullptr;
  bits += PackFlag(buffer, waiting, bits);
  if (waiting) {
    PackGameId(buffer, GameIdOf(marker->cursor->patchupData), bits);
    bits += kGameIdBits;
  }
  SendToHost(kMsgClearUnpackedRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
  cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
}
DETIP_NATIVE(sub_822D5AA0, cursorMarkerNetSyncRequestClearUnpacked);

// cursorMarkerNetSyncHandleClearUnpackedRequest(sender, cursor, buffer, offset) (name proposed): the host clears the
// crate's unpacked items (but the other avatar read) and the marker recoils. The answer goes back to the sender (294)
// with the crate; the crate's juice is marked unpacked and the cursor lets the crate go.
void cursorMarkerNetSyncHandleClearUnpackedRequest(online::liveSessionUser_s* sender, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  obj::gameIdComplete_s crateId{};
  obj::gameIdComplete_s otherId{};
  cursorMarker_s* marker = cursor->marker;
  UnpackGameId(buffer, &crateId, offset);
  avatarInst_s* crate = FindOwner(&crateId);
  const uint32_t bit = offset + kGameIdBits;
  const uint32_t otherBit = UnpackBool(buffer, &flag, bit) + bit;
  avatarInst_s* other = nullptr;
  if (flag != 0) {
    UnpackGameId(buffer, &otherId, otherBit);
    other = FindOwner(&otherId);
  }
  cursorMarkerCrateClearUnpackedItems(marker, other);
  cursorMarkerRecoil(marker, 1u, 0u);
  uint8_t* reply = GetDataBuffer(0u);
  const uint32_t bits = PackCursorKey(reply, cursor);
  PackGameId(reply, GameIdOf(crate), bits);
  SendToMember(online::liveSessionUserGetBoxKey(sender), kMsgClearUnpackedReply, reply, bits + kGameIdBits);
  ReleaseDataBuffer(reply);
  MarkJuiceUnpacked(crate);
  marker->cursor->crate = nullptr;
}
DETIP_NATIVE(sub_822D5C38, cursorMarkerNetSyncHandleClearUnpackedRequest);

// cursorMarkerNetSyncRequestFertiliserPileUse(cursor, pile): the host asked to let the cursor use the fertiliser pile
// (297); the marker waits for the reply.
void cursorMarkerNetSyncRequestFertiliserPileUse(cursorInst_s* cursor, avatarInst_s* pile) {
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t bits = PackCursorKey(buffer, cursor);
  PackGameId(buffer, GameIdOf(pile), bits);
  SendToHost(kMsgFertiliserPileRequest, buffer, bits + kGameIdBits);
  ReleaseDataBuffer(buffer);
  cursorMarkerSetWaitingForLiveReply(cursor->marker, 1u, 1u);
}
DETIP_NATIVE(sub_822D5E90, cursorMarkerNetSyncRequestFertiliserPileUse);

// cursorMarkerNetSyncSendFertiliserPileUseReply(cursor, granted, item): the host's answer to a fertiliser pile request
// sent back to the cursor's box (298): granted and the item (the tool level).
void cursorMarkerNetSyncSendFertiliserPileUseReply(cursorInst_s* cursor, uint32_t granted, uint32_t item) {
  uint8_t* buffer = GetDataBuffer(1u);
  uint32_t bits = PackCursorKey(buffer, cursor);
  bits += PackFlag(buffer, granted != 0, bits);
  const netPackInst_s* itemPack = PinataPack(kToolLevelPack);
  PackWord(itemPack, buffer, item, bits);
  SendToMember(cursor->sessionKey, kMsgFertiliserPileReply, buffer, FirstEntryBits(itemPack) + bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D5FB0, cursorMarkerNetSyncSendFertiliserPileUseReply);

// cursorMarkerNetSyncRequestBagUse(cursor, tag, fromShop, trapBait) (name proposed): the host asked to make an avatar
// from the bag (300): the cursor's position, the tag, the two flags and the head target's game id when it is one a bag
// item goes on (class 29 or 43).
void cursorMarkerNetSyncRequestBagUse(cursorInst_s* cursor, int32_t tag, uint32_t fromShop, uint32_t trapBait) {
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  uint32_t bits = ml::mlNetPosXZCompressTo(buffer, &cursor->position, keyBits, cursor->base.scene, 0) + keyBits;
  const netPackInst_s* tagPack = PinataPack(kCalloutTagPack);
  PackWord(tagPack, buffer, static_cast<uint32_t>(tag), bits);
  bits += FirstEntryBits(tagPack);
  bits += PackFlag(buffer, fromShop != 0, bits);
  bits += PackFlag(buffer, trapBait != 0, bits);
  avatarInst_s* target = cursor->target->info.avatar;
  bool onTarget = false;
  if (target != nullptr) {
    const int32_t targetClass = TagClassOf(target);
    onTarget = targetClass == kClassSeedHole || targetClass == kClassBagTarget;
  }
  bits += PackFlag(buffer, onTarget, bits);
  if (onTarget) {
    PackGameId(buffer, GameIdOf(target), bits);
    bits += kGameIdBits;
  }
  SendToHost(kMsgBagUseRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822D6168, cursorMarkerNetSyncRequestBagUse);

// cursorMarkerNetSyncHandleBagUseRequest(cursor, buffer, offset) (name proposed): the host makes the bag avatar: the
// cursor moved to the position read (at its own height), and the avatar of the tag read made at the cursor (with its
// rotation) by the cursor's tool avatar when the garden's budget has room for it, else refused. The answer goes back to
// the cursor's box (301): whether it was made, the tag and whether it was refused. Retail tests the cursor before
// moving it only; the rest reads it as given.
void cursorMarkerNetSyncHandleBagUseRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t onTarget = 0;
  uint32_t tagWord = 0;
  uint32_t first = 0;
  uint32_t second = 0;
  obj::gameIdComplete_s targetId{};
  avatarInst_s* made = nullptr;
  avatarInst_s* target = nullptr;
  bool refused = false;
  if (cursor != nullptr) {
    MoveCursorToSentPos(cursor, buffer, offset, 0u);
  }
  const netPackInst_s* tagPack = PinataPack(kCalloutTagPack);
  uint32_t bit = offset + kPosXZBits;
  CompressFrom(tagPack, buffer, &tagWord, 0u, bit);
  bit += FirstEntryBits(tagPack);
  bit += UnpackBool(buffer, &first, bit);
  bit += UnpackBool(buffer, &second, bit);
  const uint32_t targetBit = UnpackBool(buffer, &onTarget, bit) + bit;
  if (onTarget != 0) {
    UnpackGameId(buffer, &targetId, targetBit);
    target = FindOwner(&targetId);
  }
  const int32_t tag = static_cast<int32_t>(tagWord);
  const ml::mlVec pos = cursor->position;
  const ml::mlRot_s rot = cursor->rotation;
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  if (garden::gardenBudgetGetIsTagAvailable(tag, tagClass) != 0) {
    // Retail reads a missing tool's avatar from guest address 60 (zero).
    cursorTool_s* tool = cursor->tool;
    avatarInst_s* bag = tool != nullptr ? tool->avatar.get() : nullptr;
    made = entity::entityAvatarPinataBag_meCreateRealAvatar(bag, cursor->base.scene, &pos, &rot, tag, first, second, target);
  } else {
    refused = true;
  }
  uint8_t* reply = GetDataBuffer(1u);
  uint32_t bits = PackCursorKey(reply, cursor);
  bits += PackFlag(reply, made != nullptr, bits);
  PackWord(tagPack, reply, tagWord, bits);
  bits += FirstEntryBits(tagPack);
  const uint32_t lastBits = PackFlag(reply, refused, bits);
  SendToMember(cursor->sessionKey, kMsgBagUseReply, reply, lastBits + bits);
  ReleaseDataBuffer(reply);
}
DETIP_NATIVE(sub_822D6398, cursorMarkerNetSyncHandleBagUseRequest);

// cursorMarkerNetSyncHandleShopReply(marker) (name proposed; the ack, 295): the host answered the marker's shop request:
// the marked items list of the shop player of the cursor's session key is emptied, and the marker returns to the items
// (the garden's shop shown again) or leaves the shop, then recoils on every box; waiting to show its target, the head
// target is shown. The marker leaves the shop mode and stops waiting. Retail also tests the player found against 12,
// which the nine players never reach.
void cursorMarkerNetSyncHandleShopReply(cursorMarker_s* marker) {
  const int8_t key = marker->cursor->sessionKey;
  const int8_t* keys = player::playerMainGetKeys();
  int32_t player = 0;
  while (player < kShopPlayerCount && keys[player] != key) {
    ++player;
  }
  if (player < kShopPlayerCount && player != kShopPlayerNever) {
    ds::dsList2_s* list = cursorMarkerShopGetList(player);
    const int32_t mode = marker->replyAction;
    if (mode == kShopModeItems || mode == kShopModeExit) {
      uint8_t* base = list->base;
      list->listSize = 0;
      list->top = base;
      if (mode == kShopModeItems) {
        cursorMarkerShopReturnToItems(marker);
        garden::gardenShopTransToShop(marker->cursor->base.scene->game->garden);
      } else {
        cursorMarkerShopExit(marker, 0u);
      }
      cursorMarkerNetSyncSendRecoil(marker, 1u);
    }
  }
  if (marker->replyAction == kShopModeTarget) {
    avatarInst_s* target = marker->cursor->target->info.avatar;
    if (target != nullptr) {
      cursorMarkerCrateShowTargetInfo(marker, target);
    }
  }
  marker->replyAction = 0;
  cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
}
DETIP_NATIVE(sub_822D6908, cursorMarkerNetSyncHandleShopReply);

}  // namespace detip::native::cursor

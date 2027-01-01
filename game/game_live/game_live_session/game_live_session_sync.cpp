// game_live_session_sync, native: the game's message handlers of a co-op session (stage 1
// game/game_live/game_live_session/game_live_session_sync.cpp): the garden messages (65 to 82: the ground edits, the
// clock, the garden's size and the garden's other state), the join and sync of a guest's garden (83 to 113), the avatar
// and scene controller messages handed to their owners, and the sends of the garden's size and of its bool, with the
// tick that asks each joining box for its garden.

#include <bit>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_surfacemonitor.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/game/game.h"
#include "game/game_live/game_live.h"
#include "game/game_live/game_live_pending.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_types.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_game/ui_game_shop.h"

namespace detip::native::entity {

// entityAvatarPinataToyNetSyncHandleTargetedParts(msg, offset) (sub_82370D90). Native in
// entity_avatar_pinata_sweet_toy.h, declared here as defined: that header brings in stand-ins that clash with the live
// types.
void entityAvatarPinataToyNetSyncHandleTargetedParts(platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataWeatherController_meHandleLightLevels(msg, size) (sub_824132F8). Native in
// entity_scenecontrol_pinata_weathercontroller.h, declared here as defined: that header does not stand on its own.
void entitySceneControlPinataWeatherController_meHandleLightLevels(live::liveMsg_s* msg, uint32_t size);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

namespace {

// The garden width's pack (the guest's entry at 0x82BC0D48).
constexpr net::netPackEntry_s kWidthPackEntries[] = {net::IntEntry(1, 512)};

constexpr float kExpired = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 0x8204A4A0
constexpr float kJoinInterval = 5.0f;                           // 0x820E6E90

constexpr uint32_t kMsgObjNet = 124;  // objMsg: a net message for the object, with its data, bit and address
constexpr uint32_t kMsgGardenSize = 71;
constexpr uint32_t kMsgGardenBool = 80;
constexpr uint32_t kPropertiesReliable = 6;  // IgnoreOld and AckRequired
constexpr uint32_t kAvatarOwnerBitOffset = 21;

// The flags the join messages set on a joining box's record.
constexpr uint32_t kRecordFlagJoined = 0x1;
constexpr uint32_t kRecordFlagShop = 0x8;
constexpr uint32_t kRecordFlagPlayer = 0x10;
constexpr uint32_t kRecordFlagHiddenItems = 0x40;
constexpr uint32_t kRecordFlagSpecies = 0x80;
constexpr uint32_t kRecordFlagGlobalEffects = 0x100;
constexpr uint32_t kRecordFlagNoPlayer = 0x4000;
constexpr uint32_t kStateTerrain = 5;

// objMsg 124 (what the avatars and scene controllers take a net message in): the message, its bit offset, the sender
// and the message id.
struct gameLiveNetMsg_s {
  obj::objMsg_s header;                             // +0x00
  Ptr<const uint8_t> data;                          // +0x04
  uint32_t bit;                                     // +0x08
  Ptr<const live::liveNetworkAddress_s> address;    // +0x0C
  uint16_t id;                                      // +0x10
};

// The handlers of other modules take the message as their own opaque types.
live::liveMsg_s* Msg(const uint8_t* data) {
  return reinterpret_cast<live::liveMsg_s*>(const_cast<uint8_t*>(data));
}

platform::online::liveMsg_s* OnlineMsg(const uint8_t* data) {
  return reinterpret_cast<platform::online::liveMsg_s*>(const_cast<uint8_t*>(data));
}

const platform::online::liveMsgAddress_s* OnlineAddress(const live::liveNetworkAddress_s* address) {
  return reinterpret_cast<const platform::online::liveMsgAddress_s*>(address);
}

// The scene's diggable surface (the scene's surface avatar, of kind 23), null when a step is missing.
diggablesurface::diggablesurfaceInst_s* SurfaceOf(const garden::gardenMain_s* garden) {
  avatar::avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(garden->scene);
  if (background == nullptr || static_cast<int32_t>(background->objectInstance.defId) != 23) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// A net message (objMsg 124) for an avatar or a scene controller: the game id unpacked from the data's buffer, then
// the message handed to its owner.
void HandToOwner(const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
  obj::gameIdComplete_s gameId{};
  net::netPackCommonAvatarFrom(buffer, &gameId, 0, 1);
  gameLiveNetMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgObjNet);
  msg.bit = bit;
  msg.data = data;
  msg.address = address;
  uint32_t id = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), data, &id, 0, bit);
  msg.id = static_cast<uint16_t>(id);
  avatar::avatarInst_s* owner = gameIdFindOwner(&gameId, 1, 1);
  if (owner != nullptr) {
    obj::objInstSendMsg(&owner->objectInstance, &msg.header);
  }
  live::ReleaseDataBuffer(buffer);
}

// A join message to the record of the key's joining box: its flags marked, then the handler run.
template <typename Handler>
void MarkRecordAndHandle(uint32_t key, uint32_t flag, Handler handler) {
  avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(key);
  if (record == nullptr) {
    return;
  }
  record->unknown_14 |= flag;
  handler();
}

// A join message for the record of the key's joining box, when there is one.
void HandleForRecord(uint32_t key, void (*handler)(gameLiveJoin_s*, const uint8_t*, uint32_t), const uint8_t* data, uint32_t bit) {
  avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(key);
  if (record != nullptr) {
    handler(record, data, bit);
  }
}

// A join request carrying the requester's session key: unpacked and dropped again; a host (or a box without session
// 0) then answers the address.
template <typename Handler>
void AnswerJoinRequest(const uint8_t* data, uint32_t bit, Handler handler) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
  uint8_t key = 0;
  net::netPackCommonCompressSessionKeyFrom(buffer, &key, 0);
  live::ReleaseDataBuffer(buffer);
  const live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->instances[0];
  if (inst != nullptr && inst->mode != 0 && inst->hosting == 0) {
    return;
  }
  handler();
}

}  // namespace

// gameLiveSessionSyncCanJoinMember(key) (name proposed): whether a joining box's member of the first session is in
// use, together with the host's member and the default user's own member.
uint32_t gameLiveSessionSyncCanJoinMember(uint32_t key) {
  live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->instances[0];
  if (inst == nullptr) {
    return 0;
  }
  live::liveSessionGroup_s* group = &inst->group;
  if (!live::MemberInUse(live::GroupMember(group, key)) || !live::MemberInUse(live::GroupMember(group, static_cast<uint8_t>(inst->hostKey)))) {
    return 0;
  }
  const int32_t userIndex = live::liveUserGroupGetWorkspace()->defaultUser;
  uint32_t userKey = static_cast<uint32_t>(userIndex);
  if (userIndex != -1) {
    userKey = live::liveUserGroupGetSessionKey(static_cast<uint32_t>(userIndex), 0);
  }
  if (static_cast<int8_t>(userKey) <= -1 || !live::MemberInUse(live::GroupMember(group, userKey))) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_824D4FD0, gameLiveSessionSyncCanJoinMember);

// gameLiveSessionSyncInit(): the sync workspace cleared, its inbox handlers registered (the garden 65 to 82 and the
// avatars as white noise, the join 83 to 113 not), and the garden width's pack set up.
void gameLiveSessionSyncInit() {
  gameLiveSessionSync_s* sync = gameLiveSessionSyncGetWorkspace();
  sync->state = 0;
  sync->timer = 0.0f;
  sync->gardenHandler = live::liveMsgsInboxRegisterHandler(meGameLiveSessionSyncGardenMsgHandler, 65, 82, 1, nullptr);
  sync->joinHandler = live::liveMsgsInboxRegisterHandler(gameLiveSessionSyncJoinMsgHandler, 83, 113, 0, nullptr);
  sync->avatarHandlerB = live::liveMsgsInboxRegisterHandler(meGameLiveSessionSyncSendToAvatar, 161, 248, 1, nullptr);
  sync->avatarHandlerA = live::liveMsgsInboxRegisterHandler(meGameLiveSessionSyncSendToAvatar, 114, 160, 1, nullptr);
  sync->sceneControllerHandler = live::liveMsgsInboxRegisterHandler(meGameLiveSessionSyncSendToSceneController, 253, 258, 1, nullptr);
  net::netPackInstInit(&sync->widthPack, kWidthPackEntries);
}
DETIP_NATIVE(sub_824D50C8, gameLiveSessionSyncInit);

// gameLiveSessionSyncBegin(): once: the sync begun, white noise handled for session 0 on a host, and the join timer
// due.
void gameLiveSessionSyncBegin() {
  gameLiveSessionSync_s* sync = gameLiveSessionSyncGetWorkspace();
  if (sync->state == 1) {
    return;
  }
  sync->state = 1;
  if (live::liveSessionInstIsHosting(live::kSessionKeyCurrent) != 0) {
    live::liveMsgsInboxGetWorkspace()->handleWhiteNoise |= 1u;
  }
  sync->timer = 0.0f;
}
DETIP_NATIVE(sub_824D51E0, gameLiveSessionSyncBegin);

// gameLiveSessionSyncTick(): every 5 seconds once begun, each remote member in use of the first session that is not
// in the session yet, has no joining record and can join gets one (avatarNetSyncAddScene).
void gameLiveSessionSyncTick() {
  gameLiveSessionSync_s* sync = gameLiveSessionSyncGetWorkspace();
  if (sync->state != 1) {
    return;
  }
  float left = sync->timer;
  bool due = false;
  if (left > 0.0f) {
    left -= app::appGetDeltaTick();
    sync->timer = left;
    due = !(left > 0.0f) || left < kExpired;
  } else {
    due = left < kExpired;
  }
  if (!due) {
    return;
  }
  sync->timer = kJoinInterval;
  live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->instances[0];
  if (inst == nullptr) {
    return;
  }
  live::liveSessionGroup_s* group = &inst->group;
  for (uint32_t key = 0; key < live::kGroupSlots; ++key) {
    const live::liveSessionUser_s* user = live::GroupMember(group, key);
    if (!live::MemberInUse(user)) {
      continue;
    }
    if ((user->properties & live::kUserLocal) != 0 || live::liveSessionUserIsInSession(user, 0) != 0) {
      continue;
    }
    if (avatar::avatarNetSyncGetSceneFromParams(key) != nullptr || gameLiveSessionSyncCanJoinMember(key) == 0) {
      continue;
    }
    avatar::avatarNetSyncAddScene(key);
  }
}
DETIP_NATIVE(sub_824D5250, gameLiveSessionSyncTick);

// meGameLiveSessionSyncSendToAvatar(user, data, bit, address, context): an avatar message (114 to 248) from a known
// user handed to the avatar it names. Returns 0.
uint32_t meGameLiveSessionSyncSendToAvatar(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  if (user == nullptr) {
    return 0;
  }
  HandToOwner(data, bit, address);
  return 0;
}
DETIP_NATIVE(sub_824D5380, meGameLiveSessionSyncSendToAvatar);

// meGameLiveSessionSyncSendToSceneController(user, data, bit, address, context): a scene controller message (253 to
// 258) handed to the scene controller it names. Returns 0.
uint32_t meGameLiveSessionSyncSendToSceneController([[maybe_unused]] live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  HandToOwner(data, bit, address);
  return 0;
}
DETIP_NATIVE(sub_824D5488, meGameLiveSessionSyncSendToSceneController);

// meGameLiveSessionSyncGardenMsgHandler(user, data, bit, address, context): the garden messages (65 to 82), each to its
// handler: the ground edits, the clock, the garden's width (71) and its turntable count (80) set here. Returns 0, or
// the mould handler's result for 67.
uint32_t meGameLiveSessionSyncGardenMsgHandler([[maybe_unused]] live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  uint32_t header = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), data, &header, 0, bit);
  switch (header & 0xFFFF) {
    case 66:
      meRemoteSyncHandle_Garden_Dig(data, bit, address);
      return 0;
    case 67:
      return diggablesurface::diggablesurfaceNetHandleMold(Msg(data), bit);
    case 68:
      meRemoteSyncHandle_Garden_Grass(data, bit, address);
      return 0;
    case 69:
      diggablesurface::diggablesurfaceSandAndSnowHandleRemoteBrush(Msg(data), bit);
      return 0;
    case 70:
      meRemoteSyncHandle_Time_Update(data, bit);
      return 0;
    case 71: {
      uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
      live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
      int32_t width = 0;
      net::netPackInstCompressFrom(&gameLiveSessionSyncGetWorkspace()->widthPack, buffer, &width, 0, 0);
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      if (garden != nullptr) {
        garden::gardenMainUpdateGardenWidth(garden, width);
      }
      live::ReleaseDataBuffer(buffer);
      return 0;
    }
    case 72:
      diggablesurface::diggableSurfaceNetHandlePlantFieldUpdate(Msg(data), bit);
      return 0;
    case 73:
      garden::gardenHiddenItemsNetSyncHandleBatchOfItems(Msg(data), bit);
      return 0;
    case 74:
      garden::gardenHiddenItemsNetSyncHandleItemRemoved(Msg(data), bit);
      return 0;
    case 75:
      gameLiveSessionSyncHandleAvatarOwner(data, bit);
      return 0;
    case 76:
      garden::meHandleSpeciesUnlockedMsg(Msg(data), bit);
      return 0;
    case 77:
      garden::gardenGlobalEffectsNetSyncHandleEffect(Msg(data), bit);
      return 0;
    case 78:
      garden::gardenGlobalEffectsNetSyncHandleActive(Msg(data), bit);
      return 0;
    case 79:
      entity::entityAvatarPinataToyNetSyncHandleTargetedParts(OnlineMsg(data), bit);
      return 0;
    case 80: {
      uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
      live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
      uint32_t value = 0;
      net::netPackPinataCompressBoolFrom(buffer, &value, 0);
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      if (garden != nullptr) {
        garden->paving.numTurntables = value != 0 ? 1 : 0;
      }
      live::ReleaseDataBuffer(buffer);
      return 0;
    }
    case 81:
      entity::scenecontrol::entitySceneControlPinataWeatherController_meHandleLightLevels(Msg(data), bit);
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_824D5588, meGameLiveSessionSyncGardenMsgHandler);

// gameLiveSessionSyncJoinMsgHandler(user, data, bit, address, context) (name proposed): the garden join and sync
// messages (84 to 111) from a known user, each to its handler; several first mark what has arrived on the record of
// the sender's joining box (keyed by the user's session key). Returns 0.
uint32_t gameLiveSessionSyncJoinMsgHandler(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  if (user == nullptr) {
    return 0;
  }
  uint32_t header = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), data, &header, 0, bit);
  const uint32_t key = static_cast<uint8_t>(user->memberKeys[0]);
  live::liveMsg_s* msg = Msg(data);
  const platform::online::liveMsgAddress_s* from = OnlineAddress(address);
  switch (header & 0xFFFF) {
    case 84:
      avatar::avatarNetSyncReplyKey(OnlineMsg(data), bit, from);
      return 0;
    case 85:
      gameLiveSessionPropertiesReceiveJoinAccepted(data, bit);
      return 0;
    case 86: {
      uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
      live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
      uint8_t requester = 0;
      net::netPackCommonCompressSessionKeyFrom(buffer, &requester, 0);
      player::playerNetSyncSendDetails(requester, const_cast<live::liveNetworkAddress_s*>(address));
      live::ReleaseDataBuffer(buffer);
      return 0;
    }
    case 87: {
      if (garden::gardenMainGetGarden() == nullptr) {
        return 0;
      }
      uint8_t details[31] = {};
      live::liveMsgsInstUnpackUsingStaticBufferForEx(data, details, nullptr, nullptr, bit);
      if (live::liveSessionGroupUserIsSet(0, details[4]) == 0) {
        return 0;
      }
      uint8_t playerKey = 0;
      const uint32_t result = player::playerNetSyncHandleDetails(msg, bit, &playerKey);
      if (player::playerInstGetFromKey(playerKey) == nullptr) {
        return 0;
      }
      avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(playerKey);
      if (record == nullptr) {
        return 0;
      }
      const uint32_t flags = record->unknown_14 | kRecordFlagJoined;
      record->unknown_14 = flags;
      if (result == 0) {
        record->unknown_14 = flags | kRecordFlagNoPlayer;
      }
      return 0;
    }
    case 88:
      avatar::avatarNetSyncSendStartupPackets(OnlineMsg(data), bit, from);
      return 0;
    case 90:
      avatar::avatarNetSyncSendRequestedStartupPackets(key, OnlineMsg(data), bit, from);
      return 0;
    case 92:
      avatar::avatarNetSyncSendUnlockables(OnlineMsg(data), bit, from);
      return 0;
    case 93:
      MarkRecordAndHandle(key, kRecordFlagShop, [&] { ui::uiGameShopUnlockablesNetSyncHandleUnlockedItems(OnlineMsg(data), bit); });
      return 0;
    case 94:
      avatar::avatarNetSyncSendPlayerPackets(OnlineMsg(data), bit, from);
      return 0;
    case 95:
      MarkRecordAndHandle(key, kRecordFlagPlayer, [&] { player::meHandleOpenPartyMapMsg(msg, bit); });
      return 0;
    case 96:
      avatar::avatarNetSyncSendDiggableSurface(key, OnlineMsg(data), bit, from);
      return 0;
    case 97: {
      avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(key);
      if (record != nullptr && record->unknown_04 == kStateTerrain) {
        gameLiveSessionPropertiesReceiveTerrain(record, data, bit);
      }
      return 0;
    }
    case 98:
      avatar::avatarNetSyncSendHiddenItems(OnlineMsg(data), bit, from);
      return 0;
    case 99:
      MarkRecordAndHandle(key, kRecordFlagHiddenItems, [&] { garden::gardenHiddenItemsNetSyncHandleBatchOfItems(msg, bit); });
      return 0;
    case 100:
      AnswerJoinRequest(data, bit, [&] { garden::gardenAStarSendSpeciesState(const_cast<live::liveNetworkAddress_s*>(address)); });
      return 0;
    case 101:
      MarkRecordAndHandle(key, kRecordFlagSpecies, [&] { garden::meHandleSpeciesStateMsg(msg, bit); });
      return 0;
    case 102:
      AnswerJoinRequest(data, bit, [&] { garden::gardenGlobalEffectsNetSyncSendActive(const_cast<live::liveNetworkAddress_s*>(address)); });
      return 0;
    case 103:
      MarkRecordAndHandle(key, kRecordFlagGlobalEffects, [&] { garden::gardenGlobalEffectsNetSyncHandleActive(msg, bit); });
      return 0;
    case 104:
      avatar::avatarNetSyncSendGardenTime(OnlineMsg(data), bit, from);
      return 0;
    case 105:
      HandleForRecord(key, gameLiveSessionPropertiesReceiveGarden, data, bit);
      return 0;
    case 106:
      avatar::avatarNetSyncSendSceneAvatars(OnlineMsg(data), bit, from);
      return 0;
    case 107:
      HandleForRecord(key, gameLiveSessionPropertiesReceiveJoinAvatars, data, bit);
      return 0;
    case 108:
      avatar::avatarNetSyncSendGardenSettings(OnlineMsg(data), bit, from);
      return 0;
    case 109:
      HandleForRecord(key, gameLiveSessionPropertiesReceiveServices, data, bit);
      return 0;
    case 110:
      avatar::avatarNetSyncSendSceneControls(OnlineMsg(data), bit, from);
      return 0;
    case 111:
      HandleForRecord(key, gameLiveSessionPropertiesReceiveJoinServiceAvatars, data, bit);
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_824D58B8, gameLiveSessionSyncJoinMsgHandler);

// meRemoteSyncHandle_Garden_Dig(data, bit, address): a dig brush (66) unpacked and applied to the garden's surface,
// then every cursor's surface monitor (keys -1 to 3) regrabs at its position.
void meRemoteSyncHandle_Garden_Dig(const uint8_t* data, uint32_t bit, [[maybe_unused]] const live::liveNetworkAddress_s* address) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
  float x = 0.0f;
  float z = 0.0f;
  float radius = 0.0f;
  float height = 0.0f;
  float depth = 0.0f;
  uint32_t mode = 0;
  uint32_t smooth = 0;
  uint32_t flag = 0;
  diggablesurface::diggablesurfaceNetDigFrom(buffer, &x, &z, &radius, &height, &depth, &mode, &smooth, &flag);
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden != nullptr) {
    diggablesurface::diggablesurfaceDigApplyRemoteBrush(SurfaceOf(garden), x, z, radius, height, depth, mode, smooth, flag);
    for (int32_t key = -1; key < 4; ++key) {
      app::appScene_s* scene = garden->scene;
      cursor::cursorMain_s* cursors = scene != nullptr ? reinterpret_cast<cursor::cursorMain_s*>(&static_cast<scene::sceneMainPinataWorkspace_s*>(scene->game)->cursorTargets) : nullptr;
      cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(key));
      if (cursor != nullptr) {
        cursor::cursorSurfaceMonitor_meDoFullGrabAtPos(cursor->surfaceMonitor, &cursor->position);
      }
    }
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D5F28, meRemoteSyncHandle_Garden_Dig);

// meRemoteSyncHandle_Garden_Grass(data, bit, address): a grass brush (68) unpacked and applied to the garden's surface
// (locked, not instant), its tag counts then stale.
void meRemoteSyncHandle_Garden_Grass(const uint8_t* data, uint32_t bit, [[maybe_unused]] const live::liveNetworkAddress_s* address) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
  float x = 0.0f;
  float z = 0.0f;
  float radius = 0.0f;
  uint32_t mode = 0;
  uint32_t mask = 0;
  uint32_t flag = 0;
  diggablesurface::diggablesurfaceNetGrassFrom(buffer, &x, &z, &radius, &mode, &mask, &flag);
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  diggablesurface::diggablesurfaceInst_s* surface = garden != nullptr ? SurfaceOf(garden) : nullptr;
  if (surface != nullptr) {
    diggablesurface::meApplyGrassBrush(surface, x, z, radius, mode, mask, 1, 0);
    surface->tagCountCacheInvalid = 1;
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D6090, meRemoteSyncHandle_Garden_Grass);

// meRemoteSyncHandle_Time_Update(data, bit): the clock message (70): the days, and a bool when the message has extra
// bits, set on the garden and on the top garden scene's own garden when that is another.
void meRemoteSyncHandle_Time_Update(const uint8_t* data, uint32_t bit) {
  uint32_t flag = 0;
  uint8_t days[4] = {};
  uint32_t extraBits = 0;
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(data, days, buffer, &extraBits, bit);
  if (extraBits != 0) {
    net::netPackPinataCompressBoolFrom(buffer, &flag, 0);
  }
  const float value = live::LoadMsgFloat(days);
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden != nullptr) {
    gameLiveSessionSetTime(garden, &value, static_cast<int32_t>(flag));
  }
  app::appScene_s* top = garden::gardenMainGetTopMostGardenScene();
  if (top != nullptr) {
    garden::gardenMain_s* topGarden = static_cast<scene::sceneMainPinataWorkspace_s*>(top->game)->garden;
    if (topGarden != nullptr && topGarden != garden::gardenMainGetGarden()) {
      gameLiveSessionSetTime(topGarden, &value, static_cast<int32_t>(flag));
    }
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D61A8, meRemoteSyncHandle_Time_Update);

// gameLiveSessionSyncSendGardenSize(garden): the garden's width packed and sent to everyone in the current session
// (message 71).
void gameLiveSessionSyncSendGardenSize(garden::gardenMain_s* garden) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackInst_s* pack = &gameLiveSessionSyncGetWorkspace()->widthPack;
  int32_t value = garden->gardenWidth;
  net::netPackInstCompressTo(pack, buffer, &value, 0, 0);
  live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->current;
  const uint32_t bits = net::netPackInstGetSizeInBits(pack);
  if (inst != nullptr && live::IsConnected(inst)) {
    live::SendToMembers(inst, kMsgGardenSize, kPropertiesReliable, nullptr, buffer, bits);
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D62A0, gameLiveSessionSyncSendGardenSize);

// gameLiveSessionSyncHandleAvatarOwner(data, bit) (name proposed): message 75: an avatar's game id and its owner's
// value unpacked; with a garden the avatar's owner is looked up (the result is not used).
void gameLiveSessionSyncHandleAvatarOwner(const uint8_t* data, uint32_t bit) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
  obj::gameIdComplete_s gameId{};
  net::netPackCommonAvatarFrom(buffer, &gameId, 0, 1);
  uint32_t owner = 0;
  net::netPackInstCompressFrom(net::netPackPinataGetPack(net::kPinataPackXuidHalf), buffer, &owner, 0, kAvatarOwnerBitOffset);
  if (garden::gardenMainGetGarden() != nullptr) {
    gameIdFindOwner(&gameId, 1, 1);
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D6400, gameLiveSessionSyncHandleAvatarOwner);

// gameLiveSessionSyncSendGardenBool(value) (name proposed): the garden's bool (message 80) packed and sent to everyone
// in the current session.
void gameLiveSessionSyncSendGardenBool(uint32_t value) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackInst_s* pack = net::netPackPinataGetPack(net::kPinataPackBool);
  uint32_t on = value != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &on, 0, 0);
  const uint32_t bits = net::netPackInstGetSizeInBits(pack);
  live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->current;
  if (inst != nullptr && live::IsConnected(inst)) {
    live::SendToMembers(inst, kMsgGardenBool, kPropertiesReliable, nullptr, buffer, bits);
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D64D0, gameLiveSessionSyncSendGardenBool);

}  // namespace detip::native::game

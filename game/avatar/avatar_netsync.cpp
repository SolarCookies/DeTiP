// avatar_netsync, native: the avatar net sync's scenes (a list of scene records, the session key first, set up with the
// avatar pack), their lookup, adding and removal, the game ids each waits for, the four sync slots' timers, the data
// table of the class's net sync packs, and the garden join messages the host answers a joining box with (its key,
// startup packets, shop unlockables, player packets, hidden items, garden time and settings, the active scene's
// syncing instances and the garden's diggable surface).
//
// Everything here rides on the Xbox Live sessions and the game's network bit packing, reached through platform::online
// (local only for now: no sessions, nothing sent or received). Message data the original builds as guest memory keeps
// its fields in host order here; the online layer owns their byte order on the wire. The startup packet counts are
// stored a byte at a time, high byte first, as the original stores them.

#include <bit>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/garden/garden_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"
#include "game/avatar/avatar_support.h"
#include "game/budget/budget.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_list2.h"
#include "game/game_live/game_live.h"
#include "game/game_live/game_live_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"

namespace detip::native::avatar {

using namespace netsync;
namespace online = platform::online;

namespace {

using online::liveMsg_s;
using online::liveMsgAddress_s;
using online::liveSessionInst_s;
using online::liveSessionMember_s;

// The current group's session key.
constexpr uint32_t kCurrentSessionKey = 101;

constexpr float kTimerEpsilon = 0.001f;  // 0x8204A4A0
constexpr float kPacketWait = 2.0f;      // 0x820E6F80
constexpr float kSecondsToDays = std::bit_cast<float>(0x37422E45u);  // 0x82161198, 1 / 86400

// The garden join message ids, and the properties they are sent with.
constexpr uint32_t kMsgKeyReply = 85;
constexpr uint32_t kMsgStartupPackets = 89;
constexpr uint32_t kMsgDiggableSurface = 97;
constexpr uint32_t kMsgGardenTime = 105;
constexpr uint32_t kMsgSceneAvatars = 107;
constexpr uint32_t kMsgGardenSettings = 109;
constexpr uint32_t kMsgSceneControls = 111;
constexpr uint32_t kJoinProperties = 4;

// The avatar of class 23 (pinatabg) whose diggable surface the garden sends.
constexpr int32_t kSurfaceAvatarClass = 23;

// The diggable surface message: the request's piece numbers (-1 for none), the bits a message must stay under, and the
// scratch the surface packs a piece with.
constexpr int32_t kSurfacePieces = 10;
constexpr uint32_t kMsgSizeLimit = 10020;
constexpr uint32_t kSurfaceScratchBytes = 4192;
constexpr uint32_t kSurfaceSizingBytes = 1008;  // the original's frame room for the sizing pass

// The bytes a startup packet request's header and per packet words take, and the room the original's frame gives it.
constexpr uint32_t kStartupRequestBytes = 128;

// An entry of the garden's list of avatars sent to joining boxes (name proposed): the avatar's game id and its base
// tag.
struct gardenJoinAvatar_s {
  obj::gameIdComplete_s id;
  uint8_t unknown_06[2];
  int32_t baseTag;
};

// The garden's time as the join message sends it: its days, its time name and whether it has an owner.
struct gardenTimeMessage_s {
  float days;
  uint32_t timeName;
  uint32_t hasOwner;
  uint32_t budgetType;  // native only: the host garden's budget type (docs/native_budget.md 11.4)
};

// The session instance of a session key (the current group's for 101), null for none.
liveSessionInst_s* SessionOfKey(uint32_t key) {
  return key == kCurrentSessionKey ? online::liveSessionsGetCurrentGroup() : online::liveSessionsGetByKey(key);
}

// The session user of member `member` of a session's members, null for none.
online::liveSessionUser_s* MemberPlayer(liveSessionMember_s* members, uint8_t member) {
  return online::liveSessionMemberGetUser(members, static_cast<int32_t>(static_cast<int8_t>(member)));
}

// Whether member `member` of a session's members is there and connected.
bool MemberConnected(liveSessionMember_s* members, uint8_t member) {
  online::liveSessionUser_s* player = MemberPlayer(members, member);
  return player != nullptr && (*online::liveSessionUserGetFlags(player) & 1u) != 0;
}

// The running session lets the garden join messages through: there is none, it is idle, or it is the host's.
bool JoinMessagesAllowed(const liveSessionInst_s* session) {
  return session == nullptr || online::liveSessionInstGetState(session) == 0 || online::liveSessionInstGetIsHost(session) != 0;
}

// The data and the session key of a received join message, unpacked into a receive buffer.
uint8_t* UnpackJoinMessage(const liveMsg_s* msg, void* data, uint32_t offset, uint8_t* key) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), data, buffer, nullptr, offset);
  net::netPackCommonCompressSessionKeyFrom(buffer, key, 0);
  return buffer;
}

// A join message of fixed data sent to one address on the current session.
void SendJoinMessage(uint32_t msgId, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address) {
  live::liveMsgsOutboxSendEx(nullptr, kCurrentSessionKey, 1, msgId, kJoinProperties, data, extra, extraBits, reinterpret_cast<const live::liveNetworkAddress_s*>(address), 0, 1, 0, 0);
}

// A word of a join message stored at an address that need not be aligned, and read back, in host order: the message
// pack reads and writes the words it compresses as host words.
void StoreMsgWord(uint8_t* at, uint32_t value) {
  std::memcpy(at, &value, sizeof(value));
}

uint32_t LoadMsgWord(const uint8_t* at) {
  uint32_t value;
  std::memcpy(&value, at, sizeof(value));
  return value;
}

// The game ids a scene record waits for that have arrived taken off its list; `arrived` is told of each. Returns 1
// once the record's wait is over or its list is empty, 0 while its timer runs or the outbox cannot send. The walk
// keeps byte offsets into the list, stepping back over a removed block as the original does.
template <typename Arrived>
uint32_t FlushArrivedIds(avatarNetSyncScene_s* record, Arrived arrived) {
  if (record->timer > kTimerEpsilon || live::liveMsgsOutboxCanSendThisFrame() == 0) {
    return 0;
  }
  ds::dsList2_s* ids = &record->ids;
  uint32_t top = static_cast<uint32_t>(ids->top.get() - ids->base.get());
  for (uint32_t at = 0; at < top; at += kGameIdSize) {
    uint8_t* id = ids->base.get() + at;
    avatarInst_s* owner = game::gameIdFindOwner(reinterpret_cast<const obj::gameIdComplete_s*>(id), 1, 1);
    if (owner == nullptr) {
      continue;
    }
    arrived(owner);
    ds::dsList2RemoveBlock(ids, id);
    at -= kGameIdSize;
    top -= kGameIdSize;
  }
  if (record->wait < kTimerEpsilon) {
    return 1;
  }
  return ids->base.get() == ids->top.get() ? 1u : 0u;
}

// The record at a byte offset into the scene records.
avatarNetSyncScene_s* SceneAt(avatarNetSyncWorkspace_s* workspace, uint32_t at) {
  return reinterpret_cast<avatarNetSyncScene_s*>(workspace->scenes.base.get() + at);
}

// The bytes of the scene records in use.
uint32_t ScenesBytes(const avatarNetSyncWorkspace_s* workspace) {
  return static_cast<uint32_t>(workspace->scenes.top.get() - workspace->scenes.base.get());
}

// The sync slot of a slot index (a signed byte of the original's).
avatarNetSyncSlot_s* SlotOf(uint32_t slotIndex) {
  return &avatarNetSyncGetWorkspace()->syncSlots[static_cast<int8_t>(slotIndex)];
}

// A received join message answered (msgId) with the count and the game ids of the active scene's instances on a list
// that can sync. Retail quirk: without an active scene the list head is read at address 0 plus its offset; natively
// the accessors are handed a null scene.
void SendSceneInstIds(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address, ds::dsLinkedListNode_s* (*firstNode)(const app::appScene_s*), obj::objInst_s* (*fromNode)(ds::dsLinkedListNode_s*), uint32_t msgId) {
  uint8_t key = 0;
  online::meLiveMsgsInstReleaseDataBuffer(UnpackJoinMessage(msg, nullptr, offset, &key));
  uint8_t* reply = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  uint32_t bits = 0;
  uint32_t instances = 0;
  for (ds::dsLinkedListNode_s* node = firstNode(app::appSceneGetSceneInState(1)); node != nullptr; node = node->nextPtr) {
    obj::objInst_s* inst = fromNode(node);
    if (static_cast<int32_t>(obj::objNetSyncCanSync(obj::objNetSyncShouldSync(inst))) < 0) {
      continue;
    }
    bits += net::netPackCommonAvatarTo(reply, &inst->_id.complete, bits, 1);
    ++instances;
  }
  const uint32_t count = instances;
  SendJoinMessage(msgId, &count, reply, bits, address);
  online::meLiveMsgsInstReleaseDataBuffer(reply);
}

// The avatar of a node of the scene's avatar list.
obj::objInst_s* AvatarOfListNode(ds::dsLinkedListNode_s* node) {
  return &reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, avatarListNode))->objectInstance;
}

// The garden's diggable surface, null without one.
diggablesurface::diggablesurfaceInst_s* GardenSurface() {
  avatarInst_s* avatar = scene::sceneMainGetDiggableSurfaceAvatar(garden::gardenMainGetScene(garden::gardenMainGetGarden()));
  if (avatar == nullptr) {
    return nullptr;
  }
  return static_cast<int32_t>(avatar->objectInstance.defId) == kSurfaceAvatarClass ? avatarInstGetDiggableSurface(avatar) : nullptr;
}

}  // namespace

// avatarNetSyncGetWorkspace(): the avatar net sync's own state, made cleared on first use (native only: the guest's
// are statics).
avatarNetSyncWorkspace_s* netsync::avatarNetSyncGetWorkspace() {
  static avatarNetSyncWorkspace_s* const workspace = New<avatarNetSyncWorkspace_s>();
  return workspace;
}

// avatarNetSyncInit() (name proposed): the scene list made, the four sync slots cleared and the avatar pack's instance
// set up.
void avatarNetSyncInit() {
  avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  ds::dsList2ConstructX(&workspace->scenes, static_cast<int32_t>(sizeof(avatarNetSyncScene_s)), 2, 0);
  for (avatarNetSyncSlot_s& slot : workspace->syncSlots) {
    slot = avatarNetSyncSlot_s{};
  }
  netPackInst_s& pack = workspace->scenePack;
  online::netPackEntry_s* entries = online::netPackGetAvatarEntries(online::netPackAvatarEntries::kNetSyncScenes);
  pack.numOfEntries = 1;
  pack.sizeInBits = 0;
  pack.firstEntry = entries;
  pack.sizeInBytes = 0;
  online::meNetPackSetValues(entries);
  online::meNetPackRecalculateBitOffsets(&pack);
}
DETIP_NATIVE(sub_824D4C28, avatarNetSyncInit);

// avatarNetSyncGetSceneFromParams(key): the scene record of the member key, null for none.
avatarNetSyncScene_s* avatarNetSyncGetSceneFromParams(uint32_t key) {
  avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  const uint32_t top = ScenesBytes(workspace);
  const int32_t wanted = static_cast<int8_t>(key);
  for (uint32_t at = 0; at < top; at += static_cast<uint32_t>(sizeof(avatarNetSyncScene_s))) {
    avatarNetSyncScene_s* scene = SceneAt(workspace, at);
    if (static_cast<int8_t>(scene->memberKey) == wanted) {
      return scene;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_824D4E10, avatarNetSyncGetSceneFromParams);

// avatarNetSyncRemoveScene(key) (name proposed): the key's scene record released (its bit array, its id list and its
// friends list) and taken off the list, then the key withdrawn from the session.
void avatarNetSyncRemoveScene(uint32_t key) {
  avatarNetSyncScene_s* scene = avatarNetSyncGetSceneFromParams(key);
  if (scene == nullptr) {
    return;
  }
  if (scene->bits != nullptr) {
    gl::glMemFree(scene->bits);
  }
  scene->bits = nullptr;
  ds::dsList2Destruct(&scene->ids);
  if (scene->friendsList != nullptr) {
    live::liveFriendsListRelease(static_cast<live::liveFriendsListInst_s*>(scene->friendsList.get()));
    scene->friendsList = nullptr;
  }
  ds::dsList2RemoveBlock(&avatarNetSyncGetWorkspace()->scenes, scene);
  game::gameLiveMainWithdraw(key);
}
DETIP_NATIVE(sub_824D4F58, avatarNetSyncRemoveScene);

// avatarNetSyncInitDataTable(): the destroy, version 1 create and version 2 create packs set up on their entries, and
// the update's.
void avatarNetSyncInitDataTable() {
  avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  online::netPackEntry_s* entries = online::netPackGetAvatarEntries(online::netPackAvatarEntries::kDataTable);
  InitPack(&workspace->destroyPack, entries + 4, 1);
  avatarNetSyncUpdateInitDataTable();
  InitPack(&workspace->dov1CreatePack, entries + 1, 3);
  InitPack(&workspace->dov2CreatePack, entries, 1);
}
DETIP_NATIVE(sub_821EB2C0, avatarNetSyncInitDataTable);

// avatarNetSyncSceneFlushIds(record) (name proposed): the arrived game ids taken off the scene record's list.
uint32_t avatarNetSyncSceneFlushIds(avatarNetSyncScene_s* record) {
  return FlushArrivedIds(record, [](avatarInst_s*) {});
}
DETIP_NATIVE(sub_824D3798, avatarNetSyncSceneFlushIds);

// avatarNetSyncSceneFlushIdsToGarden(record) (name proposed): as avatarNetSyncSceneFlushIds, and on a client each
// arrived avatar of class 0 whose resident flag (+1120 of its pinata data) is set, or that has none, is added to the
// garden's list with its base tag.
uint32_t avatarNetSyncSceneFlushIdsToGarden(avatarNetSyncScene_s* record) {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  return FlushArrivedIds(record, [garden](avatarInst_s* owner) {
    if (garden == nullptr || live::liveSessionInstIsClient(0) == 0 || garden::gardenMainGetJoinAvatars(garden) == nullptr || owner->_pinata.tagClass != 0) {
      return;
    }
    const uint8_t* sent = avatarInstGetResidentFlag(owner);
    if (sent != nullptr && *sent == 0) {
      return;
    }
    gardenJoinAvatar_s* block = static_cast<gardenJoinAvatar_s*>(ds::dsList2Insert(garden::gardenMainGetJoinAvatars(garden)));
    block->baseTag = support::supportPinataAnimalGetBaseTag(owner->_pinata.tag);
    obj::objIdCopyComplete(&owner->objectInstance, &block->id);
  });
}
DETIP_NATIVE(sub_824D3868, avatarNetSyncSceneFlushIdsToGarden);

// avatarNetSyncRecordMembersConnected(record) (name proposed): whether the record's member, the session's own member
// and the member of the box's user group are all there and connected in the record's session.
uint32_t avatarNetSyncRecordMembersConnected(const avatarNetSyncScene_s* record) {
  const uint32_t key = record->sessionKey;
  liveSessionInst_s* session = SessionOfKey(key);
  if (session == nullptr) {
    return 0;
  }
  liveSessionMember_s* members = online::liveSessionInstGetMembers(session);
  if (members == nullptr || !MemberConnected(members, record->memberKey) || !MemberConnected(members, online::liveSessionInstGetOwnMember(SessionOfKey(key)))) {
    return 0;
  }
  uint32_t groupKey = static_cast<uint32_t>(online::liveUserGroupGetDefault());
  if (static_cast<int32_t>(groupKey) != -1) {
    groupKey = live::liveUserGroupGetSessionKey(groupKey, key);
  }
  const int32_t member = static_cast<int8_t>(groupKey);
  if (!(member > -1)) {
    return 0;
  }
  return MemberConnected(members, static_cast<uint8_t>(member)) ? 1u : 0u;
}
DETIP_NATIVE(sub_824D39A8, avatarNetSyncRecordMembersConnected);

// avatarNetSyncTickSyncSlots() (name proposed): each used sync slot's timers counted down by this tick (kept at zero or
// more); the slot stays used while any timer is at zero.
void avatarNetSyncTickSyncSlots() {
  const float tick = gl::glTickerGetSecs();
  for (avatarNetSyncSlot_s& slot : avatarNetSyncGetWorkspace()->syncSlots) {
    if (slot.used == 0) {
      continue;
    }
    slot.used = 0;
    for (float& timer : slot.timers) {
      const float left = timer;
      if (left > 0.0f) {
        const float next = left - tick;
        timer = next;
        if (!(next > 0.0f)) {
          timer = 0.0f;
        }
      }
      const int32_t done = timer == 0.0f ? 1 : 0;
      slot.used |= done;
    }
  }
}
DETIP_NATIVE(sub_824D3AE8, avatarNetSyncTickSyncSlots);

// avatarNetSyncReplyKey(msg, offset, address) (name proposed): a joining box's session key sent back to it (85) while
// the garden is open for joining (the co-op session sync begun) and that user is set.
void avatarNetSyncReplyKey(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t key = 0;
  uint8_t* buffer = UnpackJoinMessage(msg, nullptr, offset, &key);
  if (garden::gardenMainGetGarden() != nullptr && game::gameLiveSessionSyncGetWorkspace()->state == 1 && live::liveSessionGroupUserIsSet(0, key) != 0) {
    const uint32_t bits = net::netPackCommonCompressSessionKeyTo(buffer, key, 0);
    SendJoinMessage(kMsgKeyReply, nullptr, buffer, bits, address);
  }
  online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D3D98, avatarNetSyncReplyKey);

// avatarNetSyncSendStartupPackets(msg, offset, address) (name proposed): the player of the key read answers with its
// startup packet counts (89): its key byte, the value total, the packets and the values per packet.
void avatarNetSyncSendStartupPackets(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t key = 0;
  uint32_t total = 0;
  uint32_t packets = 0;
  uint32_t perPacket = 0;
  uint8_t data[13] = {};
  uint8_t* buffer = UnpackJoinMessage(msg, nullptr, offset, &key);
  player::playerInst_s* player = player::playerInstGetFromKey(key);
  player::playerNetSyncStartupGetPackets(player, &perPacket, &total, &packets);
  data[0] = player::playerInstGetKey(player);
  StoreMsgWord(data + 1, total);
  StoreMsgWord(data + 5, packets);
  StoreMsgWord(data + 9, perPacket);
  SendJoinMessage(kMsgStartupPackets, data, nullptr, 0, address);
  online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D3EA8, avatarNetSyncSendStartupPackets);

// avatarNetSyncSendRequestedStartupPackets(slot, msg, offset, address) (name proposed): the startup packets a joining
// box asks for (the request's count, then a word per packet, nonzero for one it has) sent, each that is missing and
// not waited for, with the packet's timer of the sync slot set to two seconds. Retail quirk: the count is not bounded,
// so a count above eight reaches past the slot's packet timers into the next slot.
void avatarNetSyncSendRequestedStartupPackets(uint32_t slotIndex, const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t data[kStartupRequestBytes] = {};
  uint8_t key = 0;
  uint8_t* buffer = UnpackJoinMessage(msg, data, offset, &key);
  const uint32_t count = LoadMsgWord(data + 5);
  avatarNetSyncSlot_s* slot = SlotOf(slotIndex);
  slot->used = 1;
  if (count != 0) {
    const uint32_t keyByte = key;
    float* timers = slot->timers + kSyncSlotPackets;
    for (uint32_t packet = 0; packet < count; ++packet) {
      if (LoadMsgWord(data + 13 + packet * 4) == 0 && timers[packet] == 0.0f) {
        // Stage 1 passes the message data first, in a register the function never reads.
        player::playerNetSyncStartupSendAwards(keyByte, const_cast<liveMsgAddress_s*>(address), packet);
        timers[packet] = kPacketWait;
      }
    }
  }
  online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D3FB0, avatarNetSyncSendRequestedStartupPackets);

// avatarNetSyncSendUnlockables(msg, offset, address) (name proposed): the shop unlockables of the key's player sent to
// the joining box when the session lets join messages through.
void avatarNetSyncSendUnlockables(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t key = 0;
  uint8_t* buffer = UnpackJoinMessage(msg, nullptr, offset, &key);
  if (JoinMessagesAllowed(online::liveSessionsGetByKey(0))) {
    ui::uiGameShopUnlockablesNetSyncSendUnlockedItems(player::playerInstGetFromKey(key), address);
  }
  online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D40E8, avatarNetSyncSendUnlockables);

// avatarNetSyncSendPlayerPackets(msg, offset, address) (name proposed): the key's player's net sync packets sent to the
// joining box when the session lets join messages through.
void avatarNetSyncSendPlayerPackets(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t key = 0;
  uint8_t* buffer = UnpackJoinMessage(msg, nullptr, offset, &key);
  if (JoinMessagesAllowed(online::liveSessionsGetByKey(0))) {
    player::playerNetSyncSendOpenPartyMap(player::playerInstGetFromKey(key), const_cast<liveMsgAddress_s*>(address), 1);
  }
  online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D41B8, avatarNetSyncSendPlayerPackets);

// avatarNetSyncSendHiddenItems(msg, offset, address) (name proposed): the garden's hidden items sent to the joining box
// when the session lets join messages through.
void avatarNetSyncSendHiddenItems(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t key = 0;
  uint8_t* buffer = UnpackJoinMessage(msg, nullptr, offset, &key);
  if (JoinMessagesAllowed(online::liveSessionsGetByKey(0))) {
    garden::gardenHiddenItemsNetSyncSendBatchOfItems(address, garden::gardenMainGetHiddenItems(garden::gardenMainGetGarden()), 1);
  }
  online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D45A8, avatarNetSyncSendHiddenItems);

// avatarNetSyncSendGardenTime(msg, offset, address) (name proposed): the garden's time in days, the word at +4 (the
// message's time name, the garden's width) and whether the word at +19112 is set (the message's owner flag, the
// garden's gramophone count, paving.numTurntables, which the joining box sets to 0 or 1) sent to the joining box (105)
// when the session lets join messages through. Natively the garden's budget type follows (a fourth word: the message
// is 128 bits, the guest's 96).
void avatarNetSyncSendGardenTime(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t key = 0;
  online::meLiveMsgsInstReleaseDataBuffer(UnpackJoinMessage(msg, nullptr, offset, &key));
  if (!JoinMessagesAllowed(online::liveSessionsGetByKey(0))) {
    return;
  }
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  const float secs = garden::gardenMainGetTimeSecs(garden);
  const uint32_t owner = static_cast<uint32_t>(garden->paving.numTurntables);
  gardenTimeMessage_s message;
  message.timeName = static_cast<uint32_t>(garden->gardenWidth);
  message.hasOwner = owner != 0 ? 1u : 0u;
  message.days = secs * kSecondsToDays;
  message.budgetType = static_cast<uint32_t>(budget::CurrentType());
  SendJoinMessage(kMsgGardenTime, &message, nullptr, 0, address);
}
DETIP_NATIVE(sub_824D4680, avatarNetSyncSendGardenTime);

// avatarNetSyncSendGardenSettings(msg, offset, address) (name proposed): the garden's 12 bytes of settings sent to the
// joining box (109) when the current group's session lets join messages through.
void avatarNetSyncSendGardenSettings(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  uint8_t key = 0;
  online::meLiveMsgsInstReleaseDataBuffer(UnpackJoinMessage(msg, nullptr, offset, &key));
  if (!JoinMessagesAllowed(online::liveSessionsGetCurrentGroup())) {
    return;
  }
  uint8_t settings[12];
  std::memcpy(settings, garden::gardenMainGetSettings(), sizeof(settings));
  SendJoinMessage(kMsgGardenSettings, settings, nullptr, 0, address);
}
DETIP_NATIVE(sub_824D4B10, avatarNetSyncSendGardenSettings);

// avatarNetSyncTick() (name proposed): on a client that has not started, or whenever the live module forces it, each
// scene record whose join step is done marks its member's session user as in the session and is removed; then the
// sync slots tick. The joins only tick on the frames that send, so their timers are given the time since the last of
// those: the original gives them that one frame's length, which at 30 frames a second made a wait about twice as long
// as meant and at hundreds of frames a second would hold a joining box on the loading screen for minutes.
void avatarNetSyncTick() {
  static float secsSinceJoinTick = 0.0f;
  secsSinceJoinTick += gl::glTickerGetSecs();
  avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  const bool client = live::liveSessionInstIsClient(kCurrentSessionKey) != 0;
  const bool run = (client && online::liveNetGetStarted() == 0) || online::liveNetGetForceJoinTick() != 0;
  const float joinSecs = secsSinceJoinTick;
  if (run) {
    secsSinceJoinTick = 0.0f;
  }
  if (run && workspace->scenes.listSize != 0) {
    const uint32_t step = static_cast<uint32_t>(sizeof(avatarNetSyncScene_s));
    uint32_t top = ScenesBytes(workspace);
    for (uint32_t at = 0; at < top; at += step) {
      avatarNetSyncScene_s* record = SceneAt(workspace, at);
      if (game::gameLiveSessionPropertiesJoinTick(record, joinSecs) == 0) {
        continue;
      }
      const uint32_t key = record->sessionKey;
      liveSessionInst_s* session = SessionOfKey(key);
      if (session != nullptr) {
        liveSessionMember_s* members = online::liveSessionInstGetMembers(session);
        if (members != nullptr && MemberConnected(members, record->memberKey)) {
          *online::liveSessionUserGetInSession(MemberPlayer(members, record->memberKey), key) = 1;
        }
      }
      avatarNetSyncRemoveScene(record->memberKey);
      at -= step;
      top -= step;
    }
  }
  avatarNetSyncTickSyncSlots();
}
DETIP_NATIVE(sub_824D4CF0, avatarNetSyncTick);

// avatarNetSyncAddScene(key) (name proposed): the member of the key flagged (8) and, without a scene record of its own
// yet, a cleared record made for it (its timers, bit array of 129 bits and id list), then the member flagged (32).
// Retail quirk: the member's user is read through without a null check (natively the accessor is handed what the
// original reads).
void avatarNetSyncAddScene(uint32_t key) {
  const int32_t member = static_cast<int8_t>(key);
  liveSessionInst_s* holder = online::liveSessionsGetByKey(0);
  liveSessionMember_s* members = holder != nullptr ? online::liveSessionInstGetMembers(holder) : nullptr;
  uint32_t* flags = online::liveSessionUserGetFlags(online::liveSessionMemberGetUser(members, member));
  *flags |= 8u;
  if (avatarNetSyncGetSceneFromParams(key) != nullptr) {
    return;
  }
  avatarNetSyncScene_s* record = static_cast<avatarNetSyncScene_s*>(ds::dsList2InsertAndClear(&avatarNetSyncGetWorkspace()->scenes));
  record->timer = 0.0f;
  record->memberKey = static_cast<uint8_t>(key);
  record->wait = 0.0f;
  record->sessionKey = 0;
  record->unknown_04 = 0;
  record->unknown_08 = 0;
  record->bits = ds::dsBitArrayAlloc(129);
  record->unknown_1C = 0;
  record->friendsList = nullptr;
  ds::dsList2Destruct(&record->ids);
  ds::dsList2ConstructX(&record->ids, static_cast<int32_t>(kGameIdSize), 100, 0);
  ds::dsBitArray_s* bits = record->bits;
  gl::glMemClear1(bits->base, 0, bits->numberOfBytes);
  liveSessionInst_s* holderAfter = online::liveSessionsGetByKey(0);
  liveSessionMember_s* membersAfter = holderAfter != nullptr ? online::liveSessionInstGetMembers(holderAfter) : nullptr;
  uint32_t* flagsAfter = online::liveSessionUserGetFlags(online::liveSessionMemberGetUser(membersAfter, member));
  *flagsAfter |= 32u;
}
DETIP_NATIVE(sub_824D4E58, avatarNetSyncAddScene);

// avatarNetSyncSendSceneAvatars(msg, offset, address) (name proposed): the active scene's syncing objects of its object
// list sent to the joining box (107).
void avatarNetSyncSendSceneAvatars(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  SendSceneInstIds(msg, offset, address, &scene::sceneMainGetObjNodes, &scene::sceneObjFromNode, kMsgSceneAvatars);
}
DETIP_NATIVE(sub_824D47C0, avatarNetSyncSendSceneAvatars);

// avatarNetSyncSendSceneControls(msg, offset, address) (name proposed): the active scene's syncing avatars of its
// avatar list sent to the joining box (111).
void avatarNetSyncSendSceneControls(const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  SendSceneInstIds(msg, offset, address, &scene::sceneMainGetAvatarNodes, &AvatarOfListNode, kMsgSceneControls);
}
DETIP_NATIVE(sub_824D4968, avatarNetSyncSendSceneControls);

// avatarNetSyncSendDiggableSurface(slot, msg, offset, address): on the host, the pieces of the garden's diggable
// surface a joining box asks for (up to ten) sent in as few messages (97) as fit, each piece not already on its way; a
// piece sent waits two seconds on the sync slot's timer before it is sent again. Retail quirk: the message's fixed data
// is a frame word the original never writes; natively it is 0.
void avatarNetSyncSendDiggableSurface(uint32_t slotIndex, const liveMsg_s* msg, uint32_t offset, const liveMsgAddress_s* address) {
  if (live::liveSessionInstIsClient(kCurrentSessionKey) != 0) {
    return;
  }
  uint32_t bit = 0;
  uint32_t nextBit = 0;
  const uint32_t header = 0;
  int32_t request[12] = {};
  uint8_t sizing[kSurfaceSizingBytes];
  uint8_t scratch[kSurfaceScratchBytes];
  diggablesurface::diggablesurfaceInst_s* surface = GardenSurface();
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), request, nullptr, nullptr, offset);
  avatarNetSyncSlot_s* slot = SlotOf(slotIndex);
  slot->used = 1;
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  online::netPackInst_s* flagPack = online::netPackGetFlagPack();
  online::netPackInst_s* countPack = online::netPackGetPieceCountPack();
  uint32_t pieces = 0;
  const uint32_t headerBits = live::liveMsgsSizeInBits(kMsgDiggableSurface);
  uint32_t firstBit = online::netPackGetFirstPieceBit();
  uint32_t bits = firstBit;
  nextBit = bits;
  for (int32_t index = 0; index < kSurfacePieces; ++index) {
    const int32_t piece = request[index];
    if (piece == -1) {
      continue;
    }
    float& timer = slot->timers[piece];
    if (!(timer == 0.0f)) {
      continue;
    }
    gl::glMemClear1(scratch, 0, kSurfaceScratchBytes);
    bit = 0;
    diggablesurface::diggablesurfaceNetPack(surface, sizing, &bit, static_cast<uint32_t>(piece), 1, scratch);
    if (!(bit + headerBits + bits + 1 < kMsgSizeLimit)) {
      // The message is full: its piece count written at the start and sent, and the piece tried again in the next.
      bit = pieces;
      online::netPackInstCompressTo(countPack, buffer, &bit, 0, 0);
      SendJoinMessage(kMsgDiggableSurface, &header, buffer, bits, address);
      firstBit = online::netPackGetFirstPieceBit();
      pieces = 0;
      bits = firstBit;
      --index;
    } else {
      diggablesurface::diggablesurfaceNetPack(surface, buffer, &nextBit, static_cast<uint32_t>(piece), 0, scratch);
      bit = 0;
      const uint32_t at = nextBit;
      online::netPackInstCompressTo(flagPack, buffer, &bit, 0, at);
      ++pieces;
      const uint32_t flagBits = flagPack->firstEntry[0].sizeInBits;
      timer = kPacketWait;
      bits = flagBits + at;
      firstBit = online::netPackGetFirstPieceBit();
    }
    nextBit = bits;
  }
  if (bits > firstBit) {
    // The last piece flagged as the last, the count written and the message sent.
    bit = 1;
    online::netPackInstCompressTo(flagPack, buffer, &bit, 0, bits - 1);
    bit = pieces;
    online::netPackInstCompressTo(countPack, buffer, &bit, 0, 0);
    SendJoinMessage(kMsgDiggableSurface, &header, buffer, bits, address);
  }
  online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D42B0, avatarNetSyncSendDiggableSurface);

}  // namespace detip::native::avatar

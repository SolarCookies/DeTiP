// live_session_inst_systemlink, native: the system link half of a session instance (stage 1
// game/live/live_session/live_session_inst/live_session_inst_systemlink.cpp): its key registered with the network
// stack, its mode machine, the answer to a system link search, and what every instance does: its creation and
// deletion, its tick (the members' asynchronous work, the mode change, the announcements and slot counts it sends),
// and the member messages between the boxes of a session.

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/live/live_scene_support.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

namespace {

constexpr float kRefreshInterval = 60.0f;                        // 821611C0
constexpr float kPingBest = std::bit_cast<float>(0x3F4CCCCDu);   // 0.8, 8204CCD0
constexpr float kPingScale = std::bit_cast<float>(0xBFA41A41u);  // -1.282, 821612B8
constexpr float kExpired = std::bit_cast<float>(0x3A83126Fu);    // 0.001, 8204A4A0

constexpr uint32_t kXnAddrNone = 0x8001;  // XNET_GET_XNADDR_NONE
constexpr uint32_t kPortVoiceAndData = 1000;
constexpr uint32_t kAddressFamily = 2;
constexpr uint32_t kMsgSessionCreated = 133;
constexpr uint32_t kReasonDeleted = 0x8014060Du;

constexpr uint32_t kMsgAnnounce = 13;
constexpr uint32_t kMsgSessionEnded = 14;
constexpr uint32_t kMsgSearch = 15;
constexpr uint32_t kMsgSearchReply = 21;
constexpr uint32_t kMsgSessionSlots = 22;
constexpr uint32_t kMsgMemberFlagA = 23;
constexpr uint32_t kMsgMemberFlagB = 24;
constexpr uint32_t kPropertiesReliable = 6;  // IgnoreOld and AckRequired

// The search message (15) unpacked: the game's name, whether the searcher is already in a session and its join code,
// its nonce, its NAT type and its users (words big endian).
constexpr uint32_t kSearchMsgBytes = 88;
constexpr uint32_t kSearchMsgInSession = 64;
constexpr uint32_t kSearchMsgJoinCode = 68;
constexpr uint32_t kSearchMsgNonce = 72;
constexpr uint32_t kSearchMsgNat = 80;
constexpr uint32_t kSearchMsgUsers = 84;

// A member flag message (23 or 24): the session key, the member key and the flag packed into a data buffer and sent to
// everyone in the key's session.
void SendMemberFlag(uint32_t msgId, uint32_t memberKey, uint32_t sessionKey, uint32_t on) {
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  const uint32_t key = sessionKey & 0xFF;
  uint32_t value = key;
  net::netPackInstCompressTo(&packs->sceneId, buffer, &value, 0, 0);
  value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(memberKey)));
  uint32_t bits = net::netPackInstGetSizeInBits(&packs->sceneId);
  net::netPackInstCompressTo(&packs->sessionKey, buffer, &value, 0, bits);
  value = on != 0 ? 1u : 0u;
  bits += net::netPackInstGetSizeInBits(&packs->sessionKey);
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, bits);
  bits += net::netPackInstGetSizeInBits(boolPack);
  liveSessionInst_s* inst = SessionInst(key);
  if (inst != nullptr && IsConnected(inst)) {
    SendToMembers(inst, msgId, kPropertiesReliable, nullptr, buffer, bits);
  }
  ReleaseDataBuffer(buffer);
}

// A member flag message received: its session key, member key and flag, unpacked from the data buffer.
struct MemberFlag {
  uint32_t sessionKey;
  uint32_t memberKey;
  uint32_t on;
};

MemberFlag UnpackMemberFlag(const uint8_t* data, uint32_t bit, uint8_t* buffer) {
  liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
  uint8_t sessionKey = 0;
  uint8_t memberKey = 0;
  uint32_t on = 0;
  const uint32_t keyBits = net::netPackCommonCompressSceneIdFrom(buffer, &sessionKey, 0);
  const uint32_t memberBits = net::netPackCommonCompressSessionKeyFrom(buffer, &memberKey, keyBits);
  net::netPackPinataCompressBoolFrom(buffer, &on, memberBits + keyBits);
  return {sessionKey, memberKey, on};
}

// The host's address set from its XNADDR, and the instance counted in (the voice manager on with the first).
void EnterLobby(liveSessionInst_s* inst) {
  liveNetworkAddressSetAddressFromXboxAddress(&inst->hostAddress, kAddressFamily, kPortVoiceAndData, &inst->info.hostAddress, kSessionKeyCurrent);
  liveVoiceWorkspace_s* voice = liveVoiceGetWorkspace();
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  const uint32_t deleting = voice->sessions;
  if (deleting == 0 && manager->running == 0) {
    manager->running = 1;
  }
  voice->sessions = deleting + 1;
}

uint32_t SetNewHostHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  return meHandleSetNewHost(user, data, bit, address, context);
}

}  // namespace

// liveSessionInstSendMemberFlagA(memberKey, sessionKey, on) (name proposed): message 23 to everyone in the session.
void liveSessionInstSendMemberFlagA(uint32_t memberKey, uint32_t sessionKey, uint32_t on) {
  SendMemberFlag(kMsgMemberFlagA, memberKey, sessionKey, on);
}
DETIP_NATIVE(sub_822378E8, liveSessionInstSendMemberFlagA);

// liveSessionInstHandleMemberFlagA(data, bit, address) (name proposed): message 23 received: the flag kept as flag A
// of the member in use of the key's group.
void liveSessionInstHandleMemberFlagA(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
  const MemberFlag flag = UnpackMemberFlag(data, bit, buffer);
  liveSessionInst_s* inst = SessionInst(flag.sessionKey);
  if (inst != nullptr) {
    liveSessionUser_s* member = GroupMember(&inst->group, flag.memberKey);
    if (MemberInUse(member)) {
      member->remoteTalker.flagA = flag.on;
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82237AD8, liveSessionInstHandleMemberFlagA);

// liveSessionInstSendMemberFlagB(memberKey, sessionKey, on) (name proposed): message 24 to everyone in the session.
void liveSessionInstSendMemberFlagB(uint32_t memberKey, uint32_t sessionKey, uint32_t on) {
  SendMemberFlag(kMsgMemberFlagB, memberKey, sessionKey, on);
}
DETIP_NATIVE(sub_82237C08, liveSessionInstSendMemberFlagB);

// liveSessionInstHandleMemberFlagB(data, bit, address) (name proposed): message 24 received: the flag kept as flag B
// of the member of the key's group, in use or not. Retail reads the slots from address 0 without the instance;
// natively there is no member.
void liveSessionInstHandleMemberFlagB(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
  const MemberFlag flag = UnpackMemberFlag(data, bit, buffer);
  liveSessionUser_s* member = GroupMember(GroupOf(SessionInst(flag.sessionKey)), flag.memberKey);
  if (member != nullptr) {
    member->remoteTalker.flagB = flag.on;
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82237DF8, liveSessionInstHandleMemberFlagB);

// liveSessionInstHandlePingReply(data, bit, address) (name proposed): session message 8: the reply to a quality ping,
// carrying when it was sent. Every session user of the address with a ping out takes a quality sample of the round
// trip (1 for an instant reply, falling to 0 at 0.8 seconds) and has its ping cleared.
void liveSessionInstHandlePingReply(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint8_t message[8] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  liveSessionUser_s* entry = liveSessionEntryFindMember(address, kSessionKeyCurrent, nullptr);
  if (entry == nullptr) {
    return;
  }
  const uint64_t sentAt = LoadMsg64(message);
  while (entry != nullptr) {
    const uint64_t pingedAt = static_cast<uint64_t>(entry->pingTime);
    if (static_cast<int64_t>(pingedAt) != 0) {
      const double frequency = static_cast<double>(platform::PerformanceFrequency());
      const double elapsed = static_cast<double>(static_cast<int64_t>(sentAt - pingedAt));
      const float seconds = static_cast<float>(elapsed / frequency);
      const float quality = (seconds - kPingBest) * kPingScale;
      const float sample = quality > 1.0f ? 1.0f : (std::max(0.0f, quality));
      liveSessionUserAddSample(&entry->stats[0], sample);
      entry->pingTime = 0;
    }
    entry = liveSessionEntryFindMember(address, kSessionKeyCurrent, entry);
  }
}
DETIP_NATIVE(sub_82237F10, liveSessionInstHandlePingReply);

// liveSessionInstHandleQualityUpdate(user, data, bit, address) (name proposed): session message 9: on a client, the
// host's quality value for the current session (activating or active, of the key the message names) set on the
// sending user and every session user of its address.
void liveSessionInstHandleQualityUpdate(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  if (user == nullptr) {
    return;
  }
  uint8_t message[8] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  const uint32_t key = message[4];
  if (liveSessionInstIsClient(key) == 0) {
    return;
  }
  const liveSessionInst_s* current = liveSessionGetWorkspace()->current;
  if (current == nullptr) {
    return;
  }
  const int32_t mode = current->mode;
  if ((mode != kInstStateActive && mode != kInstStateActivating) || key != current->key) {
    return;
  }
  const float quality = LoadMsgFloat(message);
  user->remoteQuality = quality;
  for (liveSessionUser_s* entry = liveSessionEntryFindMember(address, key, user); entry != nullptr; entry = liveSessionEntryFindMember(address, key, entry)) {
    entry->remoteQuality = quality;
  }
}
DETIP_NATIVE(sub_82237FF8, liveSessionInstHandleQualityUpdate);

// liveSessionInstHandleAnnounce(user, data, bit, address) (name proposed): network message 13, a box announcing its
// user (XUID) in a session. From a box with no session user yet: the object sync entry of the XUID gets the sender's
// address for the key; without an entry a host tells the sender the session is over (message 14).
uint32_t liveSessionInstHandleAnnounce(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint32_t from = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &from, 4, bit);
  const uint32_t key = from & 0xFF;
  if (user != nullptr) {
    return 0;
  }
  uint8_t message[8] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  const uint64_t xuid = LoadMsg64(message);
  liveSessionUser_s* entry = liveSessionObjSyncFindEntry(&xuid);
  if (entry != nullptr) {
    // Natively a key past the two sessions has no address to set.
    if (key < kSessionKeys && &entry->addresses[key] != address) {
      std::memcpy(&entry->addresses[key], address, sizeof(liveNetworkAddress_s));
    }
    return 0;
  }
  if (liveSessionInstIsHosting(key) != 0) {
    liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgSessionEnded, 0, nullptr, nullptr, 0, address, 0, 1, 0, 0);
  }
  return 0;
}
DETIP_NATIVE(sub_822380D0, liveSessionInstHandleAnnounce);

// liveSessionInstSystemLinkTick(inst): the mode machine's polling on system link: creating waits for the title's
// XNADDR (none ends the session), the lobby moves on once a start is asked for, ending goes to deleting and deleting
// to none. Returns 0.
int32_t liveSessionInstSystemLinkTick(liveSessionInst_s* inst) {
  switch (inst->mode) {
    case 1: {
      platform::online::XnAddr_s* xnaddr = &inst->info.hostAddress;
      uint32_t status = platform::online::GetTitleXnAddr(xnaddr);
      while (status == 0) {
        status = platform::online::GetTitleXnAddr(xnaddr);
      }
      inst->nextMode = status == kXnAddrNone ? 0 : 2;
      return 0;
    }
    case 2:
      if (inst->startRequested != 0) {
        inst->nextMode = 4;
      }
      return 0;
    case 5:
      inst->nextMode = 7;
      return 0;
    case 7:
      inst->nextMode = 0;
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_822381E8, liveSessionInstSystemLinkTick);

// liveSessionInstSystemLinkSetMode(inst, mode): leaving the lobby tells the scene and the ui (objMsg 133); leaving
// deleting unregisters the session key and shuts the instance down. Then the new mode: none clears hosting; creating
// makes and registers the session key; the lobby sets the host's address and counts the instance in; ending stops
// white noise for the key. Returns 0.
int32_t liveSessionInstSystemLinkSetMode(liveSessionInst_s* inst, uint32_t mode) {
  const int32_t previous = inst->mode;
  if (previous == 2) {
    liveSessionInstMsg_s msg{};
    obj::objMsgInit(&msg.header, kMsgSessionCreated);
    msg.inst = inst;
    SendToActiveScene(&msg);
  } else if (previous == 7) {
    platform::online::UnregisterKey(&inst->info.sessionId);
    inst->created = 0;
    liveSessionInstBothSetModeBothShutdownDeleting(inst);
  }
  inst->mode = static_cast<int32_t>(mode);
  switch (mode) {
    case 0:
      inst->hosting = 0;
      return 0;
    case 1:
      platform::online::CreateKey(&inst->info.sessionId, &inst->info.keyExchangeKey);
      platform::online::RegisterKey(&inst->info.sessionId, &inst->info.keyExchangeKey);
      inst->created = 1;
      return 0;
    case 2:
      EnterLobby(inst);
      return 0;
    case 5:
      liveMsgsInboxGetWorkspace()->handleWhiteNoise = liveMsgsInboxGetWorkspace()->handleWhiteNoise & ~KeyBit(inst->key & 0xFF);
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_822382B8, liveSessionInstSystemLinkSetMode);

// liveSessionInstSystemLinkMessageHandler(user, data, bit, address, context): a system link search (message 15) that a
// hosting current session (lobby to active) answers: same game name, NAT types that can meet, the same in session state
// and join code, joinable, and room for the searcher's users. The answer (message 21, broadcast) carries the host's
// XNADDR, the session's XNKID and XNKEY, the game's data and the searcher's nonce. Returns 0.
uint32_t liveSessionInstSystemLinkMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  liveSessionInst_s* inst = liveSessionGetWorkspace()->current;
  if (inst == nullptr) {
    return 0;
  }
  const int32_t mode = inst->mode;
  if (mode < kInstStateLobby || mode > kInstStateActive) {
    return 0;
  }
  uint32_t header = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &header, 0, bit);
  if ((header & 0xFFFF) != kMsgSearch) {
    return 0;
  }
  if (inst->mode != 0 && inst->hosting == 0) {
    return 0;
  }
  if (inst->network != kNetworkSystemLink) {
    return 0;
  }
  uint8_t search[kSearchMsgBytes] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, search, nullptr, nullptr, bit);
  if (std::strncmp(liveSearchGetWorkspace()->name, reinterpret_cast<const char*>(search), 64) != 0) {
    return 0;
  }
  const uint32_t ourNat = static_cast<uint32_t>(liveSessionGetNatType());
  const uint32_t theirNat = LoadMsgWord(search + kSearchMsgNat);
  if (theirNat == 1 && ourNat >= 2) {
    return 0;
  }
  if (theirNat >= 3) {
    return 0;
  }
  if (theirNat == 2 && ourNat >= 1) {
    return 0;
  }
  const uint32_t inSession = liveSessionInstIsActiveOrInLobbyByKey(1) != 0 ? 1u : 0u;
  const uint32_t theirInSession = LoadMsgWord(search + kSearchMsgInSession);
  if (theirInSession != inSession) {
    return 0;
  }
  if (theirInSession == 1) {
    const uint32_t joinCode = LoadMsgWord(search + kSearchMsgJoinCode);
    if (joinCode != 0 && joinCode != game::gameLiveSessionPropertiesGetJoinCode()) {
      return 0;
    }
  }
  if (liveSessionInstCanBeJoined(inst) == 0) {
    return 0;
  }
  if (liveSessionGetWorkspace()->current->publicSlots < LoadMsgWord(search + kSearchMsgUsers)) {
    return 0;
  }
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(1));
  uint32_t bits = 0;
  liveSessionGetWorkspace()->joinDataFn(buffer, &bits);
  uint8_t reply[kSearchReplyBytes] = {};
  std::memcpy(reply, &inst->info.hostAddress, 36);
  std::memcpy(reply + 36, &inst->info.sessionId, 8);
  std::memcpy(reply + 44, &inst->info.keyExchangeKey, 16);
  StoreMsgWord(reply + 60, bits);
  std::memcpy(reply + 64, search + kSearchMsgNonce, 8);
  Ptr<liveMsgsStorage_s> storage = nullptr;
  liveMsgsOutboxSendEx(&storage, kSessionKeyCurrent, kChannelBroadcast, kMsgSearchReply, 0, reply, buffer, bits, nullptr, 0, 1, 0, 0);
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_82238480, liveSessionInstSystemLinkMessageHandler);

// liveSessionInstCreate(slot, key, network) (name proposed): a new instance for the key and network in the slot,
// every field cleared, its timers set (1 and 60 seconds), its group's four member slots emptied, its inbox handler
// reset, and the host migration's handler (ids 47 to 50) and callback list set up.
void liveSessionInstCreate(Ptr<liveSessionInst_s>* slot, uint32_t key, uint32_t network) {
  liveSessionInst_s* inst = static_cast<liveSessionInst_s*>(liveMemAlloc(sizeof(liveSessionInst_s)));
  *slot = inst;
  inst->key = key;
  inst->userIndex = 0;
  inst->network = network;
  inst->mode = 0;
  inst->nextMode = 0;
  inst->created = 0;
  inst->publicSlots = 0;
  inst->privateSlots = 0;
  inst->publicFilled = 0;
  inst->privateFilled = 0;
  inst->flags = 0;
  inst->createdFlags = 0;
  inst->slotAllocationDirty = 0;
  inst->hosting = 0;
  inst->unknown_1F4 = 1.0f;
  inst->updateTimer = kRefreshInterval;
  inst->handle = 0;
  inst->unknown_9C = 0;
  inst->unknown_1E0 = 0;
  inst->startRequested = 0;
  inst->isMultiplayerGame = 0;
  inst->openForJoining = 0;
  inst->hostKey = 0;
  inst->lostConnection = 0;
  std::memset(&inst->overlapped, 0, sizeof(inst->overlapped));
  inst->hostAddress.addressSet = 0;
  liveSessionGroup_s* group = &inst->group;
  group->inst = inst;
  group->addCount = 0;
  group->remoteUserTotal = 0;
  group->uniqueRemoteCount = 0;
  group->uniqueCount = 0;
  group->leftSent = 0;
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    liveSessionGroupSlot_s& member = group->slots[i];
    member.member = nullptr;
    member.key = -1;
    member.privateSlot = 0;
    member.join = 0;
    std::memset(&member.overlapped, 0, sizeof(member.overlapped));
    member.ownAdded = 0;
    member.addedByAll = 0;
    for (uint32_t& flag : member.localFlags) {
      flag = 0;
    }
    group->uniqueRemoteKeys[i] = -1;
    group->uniqueKeys[i] = -1;
  }
  liveSessionInstResetInboxHandler(*slot);
  liveSessionInst_s* created = *slot;
  liveSessionHostMigrate_s* migrate = &created->hostMigration;
  migrate->inst = created;
  migrate->handler = liveMsgsInboxRegisterHandler(SetNewHostHandler, 47, 50, 0, migrate);
  ds::dsMemoryContainerConstruct(&migrate->callbacks.memoryContainer, sizeof(liveSessionHostMigrateCallback_s));
  migrate->callbacks.freeListSentinel.first = nullptr;
  migrate->callbacks.freeListSentinel.last = nullptr;
  migrate->callbacks.blockSize = sizeof(liveSessionHostMigrateCallback_s);
  migrate->callbacks.numFreeBlocks = 0;
  migrate->mode = 0;
}
DETIP_NATIVE(sub_82238790, liveSessionInstCreate);

// liveSessionInstDelete(inst) (name proposed): every member removed from the group, the online side cleaned up, the
// callback list's memory destroyed and the instance freed. Returns 0.
int32_t liveSessionInstDelete(liveSessionInst_s* inst) {
  liveSessionGroupRemoveAll(&inst->group, kReasonDeleted);
  meLiveSessionInstLiveCleanup(inst);
  ds::dsMemoryContainerDestruct(&inst->hostMigration.callbacks.memoryContainer);
  liveMemFree(inst);
  return 0;
}
DETIP_NATIVE(sub_822389A8, liveSessionInstDelete);

// liveSessionInstTickInst(inst, current) (name proposed): one instance's tick: its members' finished asynchronous
// joins collected and their added by all state checked (on a host, or without a session), the mode the machine asked
// for set and the network's tick run; then, in the lobby or active, our user announced to the session (message 13)
// when the outbox sends this frame; the refresh timer run down; and a host's changed slot counts sent (message 22).
// Returns 0.
int32_t liveSessionInstTickInst(liveSessionInst_s* inst, uint32_t current) {
  liveSessionGroup_s* group = &inst->group;
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    liveSessionGroupSlot_s* slot = &group->slots[i];
    if (!MemberInUse(slot->member)) {
      continue;
    }
    platform::AsyncResult_s* overlapped = &slot->overlapped;
    if (slot->join != 0 && overlapped->internalLow != kErrorIoPending) {
      const uint32_t result = platform::AsyncGetResult(overlapped, nullptr, 0);
      if (result != 0 && result != kErrorIoPending) {
        platform::AsyncGetExtendedError(overlapped);
      }
      slot->join = 0;
    }
    const liveSessionInst_s* owner = group->inst;
    if (owner != nullptr && owner->mode != 0 && owner->hosting == 0) {
      continue;
    }
    meLiveSessionGroupCheckUserAddedByAll(group, slot);
  }

  const int32_t next = inst->nextMode;
  if (inst->mode != next) {
    const uint32_t network = inst->network;
    if (network == kNetworkLive) {
      liveSessionInstLiveSetMode(inst, static_cast<uint32_t>(next));
    } else if (network == kNetworkSystemLink) {
      liveSessionInstSystemLinkSetMode(inst, static_cast<uint32_t>(next));
    } else if (network == kNetworkNone) {
      if (inst->mode == 7) {
        liveSessionInstBothSetModeBothShutdownDeleting(inst);
      }
      inst->mode = next;
      if (next == 0) {
        inst->hosting = 0;
      } else if (next == 2) {
        liveVoiceWorkspace_s* voice = liveVoiceGetWorkspace();
        liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
        const uint32_t deleting = voice->sessions;
        if (deleting == 0 && manager->running == 0) {
          manager->running = 1;
        }
        voice->sessions = deleting + 1;
      }
    }
  }

  const int32_t mode = inst->mode;
  if (mode != 0) {
    const uint32_t network = inst->network;
    if (network == kNetworkLive) {
      liveSessionInstLiveTick(inst);
    } else if (network == kNetworkSystemLink) {
      liveSessionInstSystemLinkTick(inst);
    } else if (network == kNetworkNone) {
      if (mode == 2) {
        if (inst->startRequested != 0) {
          inst->nextMode = 4;
        }
      } else if (mode == 5) {
        inst->nextMode = 7;
      } else if (mode == 7) {
        inst->nextMode = 0;
      }
    }
  }

  const int32_t now = inst->mode;
  if (now == kInstStateLobby || now == kInstStateActive) {
    const bool announce = HeldBackClient() || liveMsgsOutboxGetWorkspace()->sendingThisFrame != 0;
    const int32_t userIndex = liveUserGroupGetWorkspace()->defaultUser;
    if (announce && userIndex != -1 && liveUserGroupGetWorkspace()->users[userIndex].set != 0) {
      uint8_t xuid[8];
      StoreMsg64(xuid, liveUserGroupGetWorkspace()->users[userIndex].userId);
      if (now == kInstStateLobby || now == kInstStateActive || now == kInstStateActivating) {
        SendToMembers(inst, kMsgAnnounce, 0, xuid, nullptr, 0);
      }
    }
  }

  float& timer = inst->updateTimer;
  float left = timer;
  if (left > 0.0f) {
    left -= app::appGetDeltaTick();
    timer = left;
    if (!(left > 0.0f)) {
      timer = 0.0f;
    }
  }
  if (timer < kExpired) {
    liveSessionInstRefreshFlags(inst);
  }

  if (inst->slotAllocationDirty == 0) {
    return 0;
  }
  const int32_t state = inst->mode;
  if (state != 0 && inst->hosting == 0) {
    return 0;
  }
  uint8_t slots[17];
  const uint32_t counts[4] = {inst->privateSlots, inst->privateFilled, inst->publicSlots, inst->publicFilled};
  slots[0] = static_cast<uint8_t>(inst->key);
  for (uint32_t i = 0; i < 4; ++i) {
    StoreMsgWord(slots + 1 + i * 4, counts[i]);
  }
  if (state == kInstStateLobby || state == kInstStateActive || state == kInstStateActivating) {
    SendToMembers(inst, kMsgSessionSlots, kPropertiesReliable, slots, nullptr, 0);
  }
  inst->slotAllocationDirty = 0;
  return 0;
}
DETIP_NATIVE(sub_82238A08, liveSessionInstTickInst);

}  // namespace detip::native::live

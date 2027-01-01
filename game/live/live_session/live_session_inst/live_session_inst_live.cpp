// live_session_inst_live, native: the online half of a session instance (stage 1
// game/live/live_session/live_session_inst/live_session_inst_live.cpp): its session created, started, ended and deleted
// through the mode machine, the asynchronous calls polled by the tick, and the instances' network and session message
// handlers (ids 1 to 26) that both halves share.

#include <cstring>

#include "core/native.h"
#include "game/live/live_scene_support.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kErrorSuccess = 0;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorIncomplete = 996;

constexpr uint32_t kMsgSessionCreated = 133;  // objMsg: the instance's session is created

constexpr uint32_t kContextGameType = 0x800A;
constexpr uint32_t kContextGameMode = 0x800B;
constexpr uint32_t kContextZero = 0;
constexpr uint32_t kPrivilegeMultiplayer = 254;

constexpr uint32_t kPropertyAckRequired = 4;

constexpr uint32_t kFlagHost = 0x1;
constexpr uint32_t kFlagPresence = 0x2;
constexpr uint32_t kFlagMatchmaking = 0x8;
constexpr uint32_t kFlagsJoinability = 0xF00;

constexpr uint32_t kReasonRemoved = 0x8014060Fu;
constexpr uint32_t kReasonSessionEnded = 0x80140613u;
constexpr uint32_t kResultSessionEnded = 0x00140611u;

constexpr uint32_t kPortVoiceAndData = 1000;
constexpr uint32_t kAddressFamily = 2;

// Message ids of the instances' network messages (11 to 26).
constexpr uint32_t kMsgAnnounce = 13;
constexpr uint32_t kMsgSessionEnded = 14;
constexpr uint32_t kMsgRemoveMembers = 16;
constexpr uint32_t kMsgMemberList = 17;
constexpr uint32_t kMsgMemberFlags = 18;
constexpr uint32_t kMsgMemberReady = 19;
constexpr uint32_t kMsgMemberReadyRequest = 20;
constexpr uint32_t kMsgSessionSlots = 22;
constexpr uint32_t kMsgMemberFlagA = 23;
constexpr uint32_t kMsgMemberFlagB = 24;
constexpr uint32_t kMsgWhiteNoise = 25;

// Message ids of the instances' session messages (1 to 10).
constexpr uint32_t kMsgQuality = 7;
constexpr uint32_t kMsgPingReply = 8;
constexpr uint32_t kMsgQualityUpdate = 9;

// The asynchronous call's results the instance takes as begun (success, a bad parameter, or still pending); anything
// else asks for the overlapped's extended error.
void CheckOverlapped(uint32_t result, platform::AsyncResult_s* overlapped) {
  if (result != kErrorSuccess && result != kErrorInvalidParameter && result != kErrorIoPending) {
    platform::AsyncGetExtendedError(overlapped);
  }
}

// The host migration's tick, in the lobby and while active: enforcing the leadership, or settling a new host.
void TickHostMigration(liveSessionInst_s* inst) {
  const int32_t state = static_cast<int32_t>(inst->hostMigration.mode);
  if (state == 2) {
    meEnforceLeadership(&inst->hostMigration);
  } else if (state == 5) {
    meSetNewHostTick(&inst->hostMigration);
  }
}

uint32_t UnpackField(const uint8_t* data, uint32_t field, uint32_t bit) {
  uint32_t value = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &value, field, bit);
  return value;
}

}  // namespace

// liveSessionInstLiveTick(inst): the mode machine's polling: the asynchronous session calls finished (create, start,
// end), the scene and the ui told the session is created (objMsg 133), the host migration ticked, and the next mode
// asked for. Returns 0.
int32_t liveSessionInstLiveTick(liveSessionInst_s* inst) {
  uint32_t result = 0;
  platform::AsyncResult_s* overlapped = &inst->overlapped;
  switch (inst->mode) {
    case 1: {
      result = 0;
      if (meLiveSessionInstLiveProcessOverlap(overlapped, &result) == 0) {
        return 0;
      }
      if (result != 0) {
        inst->nextMode = 0;
        inst->created = 0;
        return 0;
      }
      liveSessionInstMsg_s msg{};
      obj::objMsgInit(&msg.header, kMsgSessionCreated);
      msg.inst = inst;
      SendToActiveScene(&msg);
      inst->nextMode = 2;
      return 0;
    }
    case 2:
      TickHostMigration(inst);
      if (inst->startRequested != 0) {
        inst->nextMode = 3;
      }
      return 0;
    case 3:
      result = 0;
      TickHostMigration(inst);
      if (meLiveSessionInstLiveProcessOverlap(overlapped, &result) != 0) {
        inst->nextMode = result != 0 ? 7 : 4;
      }
      return 0;
    case 4:
      TickHostMigration(inst);
      return 0;
    case 5:
      result = 0;
      if (meLiveSessionInstLiveProcessOverlap(overlapped, &result) != 0) {
        inst->nextMode = 6;
      }
      return 0;
    case 6:
      inst->nextMode = 7;
      return 0;
    case 7:
      if (overlapped->internalLow != kErrorIoPending) {
        inst->nextMode = 0;
      }
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82236850, liveSessionInstLiveTick);

// liveSessionInstLiveSetMode(inst, mode): leaving creating clears the overlapped; leaving deleting also shuts the
// instance down and cleans it up. Then the new mode: none cleans up; the lobby starts the QoS listen, refreshes the
// instance, sets the host's address and counts the instance in (the voice manager on with the first); activating
// starts the session; ending ends it (a client goes straight to ended) and stops white noise for the key; ended removes
// every member in use; deleting deletes the session. Returns 0.
int32_t liveSessionInstLiveSetMode(liveSessionInst_s* inst, uint32_t mode) {
  const int32_t previous = inst->mode;
  if (previous == 1) {
    std::memset(&inst->overlapped, 0, sizeof(inst->overlapped));
  } else if (previous == 7) {
    std::memset(&inst->overlapped, 0, sizeof(inst->overlapped));
    liveSessionInstBothSetModeBothShutdownDeleting(inst);
    meLiveSessionInstLiveCleanup(inst);
  }
  inst->mode = static_cast<int32_t>(mode);
  platform::AsyncResult_s* overlapped = &inst->overlapped;
  switch (mode) {
    case 0:
      inst->hosting = 0;
      meLiveSessionInstLiveCleanup(inst);
      return 0;
    case 2: {
      liveSearchInstLiveStartQosListen();
      liveSessionInstRefreshFlags(inst);
      liveNetworkAddressSetAddressFromXboxAddress(&inst->hostAddress, kAddressFamily, kPortVoiceAndData, &inst->info.hostAddress, kSessionKeyCurrent);
      liveVoiceWorkspace_s* voice = liveVoiceGetWorkspace();
      liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
      const uint32_t deleting = voice->sessions;
      if (deleting == 0 && manager->running == 0) {
        manager->running = 1;
      }
      voice->sessions = deleting + 1;
      return 0;
    }
    case 3:
      CheckOverlapped(platform::online::SessionStart(inst->handle, 0, overlapped), overlapped);
      return 0;
    case 5:
      if (inst->hosting == 0) {
        inst->nextMode = 6;
        inst->mode = 6;
      } else {
        CheckOverlapped(platform::online::SessionEnd(inst->handle, overlapped), overlapped);
      }
      liveMsgsInboxGetWorkspace()->handleWhiteNoise = liveMsgsInboxGetWorkspace()->handleWhiteNoise & ~KeyBit(inst->key & 0xFF);
      return 0;
    case 6: {
      const int32_t count = static_cast<int32_t>(inst->group.uniqueRemoteCount);
      for (int32_t i = 0; i < count; ++i) {
        const uint32_t key = static_cast<uint8_t>(inst->group.uniqueRemoteKeys[i]);
        if (static_cast<int8_t>(key) <= -1 || !MemberInUse(GroupMember(&inst->group, key))) {
          continue;
        }
        liveSessionGroup_s* group = &inst->group;
        const liveNetworkAddress_s* address = liveSessionGroupGetAddress(group, key);
        liveSessionGroupRemoveByKeyOrAddress(group, key, address, kReasonRemoved);
      }
      return 0;
    }
    case 7:
      CheckOverlapped(platform::online::SessionDelete(inst->handle, overlapped), overlapped);
      inst->created = 0;
      inst->hostMigration.mode = 0;
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82236A70, liveSessionInstLiveSetMode);

// meLiveSessionInstLiveCleanup(inst): the overlapped, the session id and its key cleared, the start request dropped and
// the session's handle closed. Returns what the close returned, else 0.
uint32_t meLiveSessionInstLiveCleanup(liveSessionInst_s* inst) {
  std::memset(&inst->overlapped, 0, sizeof(inst->overlapped));
  std::memset(&inst->info.sessionId, 0, sizeof(inst->info.sessionId));
  std::memset(&inst->info.keyExchangeKey, 0, sizeof(inst->info.keyExchangeKey));
  const platform::Handle handle = inst->handle;
  inst->startRequested = 0;
  if (handle == 0) {
    return 0;
  }
  const uint32_t closed = static_cast<uint32_t>(platform::HandleClose(handle));
  inst->handle = 0;
  return closed;
}
DETIP_NATIVE(sub_82236D30, meLiveSessionInstLiveCleanup);

// meLiveSessionInstLiveProcessOverlap(overlapped, result): whether the asynchronous call has finished; its extended
// error (996, incomplete, while it runs) goes to result when there is one.
uint32_t meLiveSessionInstLiveProcessOverlap(platform::AsyncResult_s* overlapped, uint32_t* result) {
  const uint32_t complete = overlapped->internalLow != kErrorIoPending ? 1u : 0u;
  const uint32_t error = complete != 0 ? platform::AsyncGetExtendedError(overlapped) : kErrorIncomplete;
  if (result != nullptr) {
    *result = error;
  }
  return complete;
}
DETIP_NATIVE(sub_82236DB0, meLiveSessionInstLiveProcessOverlap);

// meLiveSessionInstLiveStartSession(inst, a, params): the game's start callback, the user's game type, mode and
// context from the params, the session flags settled (host, presence and matchmaking only for one session and with the
// privileges) and the session created. The instance waits in creating for it. Returns 0.
int32_t meLiveSessionInstLiveStartSession(liveSessionInst_s* inst, uint32_t a, const uint32_t* params) {
  liveSessionGetWorkspace()->startFn(0);
  const meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  inst->userIndex = static_cast<uint32_t>(group->defaultUser);
  if (params != nullptr) {
    platform::online::UserSetContext(static_cast<uint32_t>(group->defaultUser), kContextGameType, params[2]);
    platform::online::UserSetContext(inst->userIndex, kContextGameMode, params[1]);
    platform::online::UserSetContext(inst->userIndex, kContextZero, params[3]);
    inst->flags |= params[4];
  }
  if (inst->hosting != 0) {
    inst->flags |= kFlagHost;
  }
  uint32_t flags = inst->flags;
  if ((flags & kFlagPresence) != 0 && liveSessionInstCountPresenceSessions() > 1) {
    inst->flags = flags & ~kFlagPresence;
  }
  const uint32_t userIndex = inst->userIndex;
  int32_t privilege = 0;
  platform::online::UserCheckPrivilege(userIndex, kPrivilegeMultiplayer, &privilege);
  if (privilege == 0 || liveUserPrivilegeCanViewUserCreateContent(userIndex) != 0) {
    inst->flags &= ~kFlagMatchmaking;
  }
  flags = inst->flags;
  if ((flags & kFlagMatchmaking) != 0 && liveSessionInstCountPresenceSessions() > 1) {
    inst->flags = flags & ~kFlagMatchmaking;
  }
  flags = inst->flags;
  if ((flags & kFlagPresence) == 0) {
    inst->flags = flags & ~kFlagsJoinability;
  }
  platform::AsyncResult_s* overlapped = &inst->overlapped;
  std::memset(overlapped, 0, sizeof(*overlapped));
  const uint32_t created = platform::online::SessionCreate(inst->flags, inst->userIndex, inst->publicSlots, inst->privateSlots, &inst->nonce, &inst->info, overlapped, &inst->handle);
  CheckOverlapped(created, overlapped);
  flags = inst->flags;
  inst->created = 1;
  inst->nextMode = 1;
  inst->createdFlags = flags & kFlagsJoinability;
  inst->flags = flags & ~kFlagsJoinability;
  return 0;
}
DETIP_NATIVE(sub_82236E18, meLiveSessionInstLiveStartSession);

// The instances' network message handler (user, data, bit, address, context), ids 11 to 26: each message to its
// handler. A session ended (14) empties the key's group and answers 0x00140611; the session slots (22) set the
// instance's slot counts; the white noise switch (25) turns white noise on or off for a session key.
uint32_t liveSessionInstNetworkMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  switch (UnpackField(data, 0, bit) & 0xFFFF) {
    case kMsgAnnounce:
      liveSessionInstHandleAnnounce(user, data, bit, address);
      return 0;
    case kMsgSessionEnded: {
      const uint32_t key = UnpackField(data, 4, bit) & 0xFF;
      if (liveSessionInstIsActive(key) == 0) {
        return 0;
      }
      liveSessionGroupRemoveAll(GroupOf(SessionInst(key)), kReasonSessionEnded);
      return kResultSessionEnded;
    }
    case kMsgRemoveMembers:
      return liveSessionInstHandleRemoveMembers(user, data, bit, address);
    case kMsgMemberList: {
      uint8_t list[112] = {};
      liveMsgsInstUnpackUsingStaticBufferForEx(data, list, nullptr, nullptr, bit);
      liveSessionGroupHandleMemberList(list, address);
      return 0;
    }
    case kMsgMemberFlags:
      liveSessionInstHandleMemberFlags(data, bit, address);
      return 0;
    case kMsgMemberReady:
      liveSessionInstHandleMemberReady(data, bit, address);
      return 0;
    case kMsgMemberReadyRequest:
      if (user != nullptr) {
        liveSessionInstSendMemberReady();
      }
      return 0;
    case kMsgSessionSlots: {
      uint8_t slots[20] = {};
      liveMsgsInstUnpackUsingStaticBufferForEx(data, slots, nullptr, nullptr, bit);
      liveSessionInst_s* inst = SessionInst(slots[0]);
      // Retail quirk: with no instance the counts are written at low guest addresses; natively nothing is.
      if (inst == nullptr) {
        return 0;
      }
      inst->privateSlots = LoadMsgWord(slots + 1);
      inst->updateTimer = 0.0f;
      inst->privateFilled = LoadMsgWord(slots + 5);
      inst->publicSlots = LoadMsgWord(slots + 9);
      inst->publicFilled = LoadMsgWord(slots + 13);
      return 0;
    }
    case kMsgMemberFlagA:
      liveSessionInstHandleMemberFlagA(data, bit, address);
      return 0;
    case kMsgMemberFlagB:
      liveSessionInstHandleMemberFlagB(data, bit, address);
      return 0;
    case kMsgWhiteNoise: {
      uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
      uint32_t flag = 0;
      liveMsgsInstUnpackUsingStaticBufferForEx(data, &flag, buffer, nullptr, bit);
      uint8_t key = 0;
      const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &flag, 0);
      net::netPackCommonCompressSceneIdFrom(buffer, &key, bits);
      const uint32_t mask = KeyBit(key);
      liveMsgsInboxInst_s* inbox = liveMsgsInboxGetWorkspace();
      if (flag != 0) {
        inbox->handleWhiteNoise |= mask;
      } else {
        inbox->handleWhiteNoise &= ~mask;
      }
      ReleaseDataBuffer(buffer);
      return 0;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82236FF8, liveSessionInstNetworkMessageHandler);

// The instances' session message handler (user, data, bit, address, context), ids 1 to 10: the connection quality (7)
// added to every session user of the address, the ping reply (8) and the host's quality (9). Returns 0.
uint32_t liveSessionInstSessionMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  const uint32_t id = UnpackField(data, 0, bit) & 0xFFFF;
  if (id == kMsgQualityUpdate) {
    liveSessionInstHandleQualityUpdate(user, data, bit, address);
    return 0;
  }
  if (id == kMsgPingReply) {
    liveSessionInstHandlePingReply(data, bit, address);
    return 0;
  }
  if (id != kMsgQuality) {
    return 0;
  }
  uint8_t message[8] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  liveSessionUser_s* entry = liveSessionEntryFindMember(address, kSessionKeyCurrent, nullptr);
  if (entry == nullptr) {
    return 0;
  }
  const float latest = LoadMsgFloat(message + 4);
  const float sample = LoadMsgFloat(message);
  while (entry != nullptr) {
    liveSessionUserAddSample(&entry->stats[1], sample);
    entry->remoteQuality = latest;
    entry = liveSessionEntryFindMember(address, kSessionKeyCurrent, entry);
  }
  return 0;
}
DETIP_NATIVE(sub_82237360, liveSessionInstSessionMessageHandler);

// The remove members message (16) (user, data, bit, address): the session key, four member keys and a reason; each
// member in use of the key's instance removed. Returns the last removal that returned something, else 0.
uint32_t liveSessionInstHandleRemoveMembers(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint8_t message[12] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  liveSessionInst_s* inst = SessionInst(message[0]);
  uint32_t result = 0;
  if (inst == nullptr) {
    return result;
  }
  const uint32_t reason = LoadMsgWord(message + 5);
  liveSessionGroup_s* group = &inst->group;
  for (uint32_t i = 0; i < 4; ++i) {
    const uint32_t key = message[1 + i];
    if (static_cast<int8_t>(key) <= -1 || !MemberInUse(GroupMember(group, key))) {
      continue;
    }
    const uint32_t removed = liveSessionGroupRemoveByKeyOrAddress(group, key, address, reason);
    if (removed != 0) {
      result = removed;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82237470, liveSessionInstHandleRemoveMembers);

// The member flags message (18) (data, bit, address): the session key, a member key and four flags; each flag set
// marks the member as added by the member of that slot (the four slots' local flags of the key's group).
void liveSessionInstHandleMemberFlags(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint8_t message[8] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  liveSessionInst_s* inst = SessionInst(message[0]);
  const int32_t key = static_cast<int8_t>(message[1]);
  // Retail quirk: no instance, or a key outside the four, writes outside the group; natively nothing is written.
  if (inst == nullptr || key < 0 || key >= static_cast<int32_t>(kGroupSlots)) {
    return;
  }
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    if (message[2 + i] != 0) {
      inst->group.slots[i].localFlags[key] = 1;
    }
  }
}
DETIP_NATIVE(sub_82237558, liveSessionInstHandleMemberFlags);

// The member ready message (19) (data, bit, address): a member in use of the key's instance marked added by all, then
// the ui's user's two member flags (headset and setting) sent to everyone in the session.
void liveSessionInstHandleMemberReady(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint8_t message[8] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  liveSessionInst_s* inst = SessionInst(message[0]);
  if (inst == nullptr) {
    return;
  }
  const uint32_t key = message[1];
  liveSessionGroupSlot_s* slot = GroupSlot(&inst->group, key);
  const liveSessionUser_s* member = slot != nullptr ? static_cast<liveSessionUser_s*>(slot->member) : nullptr;
  if (member == nullptr || (member->properties & kUserInUse) == 0) {
    return;
  }
  slot->addedByAll = 1;
  const uint32_t userIndex = ui::uiSystemInstGetUserIndex();
  const int32_t set = liveUserGroupGetWorkspace()->users[userIndex].set;
  const uint32_t userKey = set != 0 ? liveUserGroupGetSessionKey(userIndex, inst->key & 0xFF) : 0xFFFFFFFFu;
  const liveSessionUser_s* sessionUser = GroupMember(&inst->group, userKey);
  const uint32_t ownKey = set != 0 ? liveUserGroupGetSessionKey(userIndex, inst->key & 0xFF) : 0xFFFFFFFFu;
  liveSessionInstSendMemberFlagA(ownKey, inst->key & 0xFF, sessionUser != nullptr ? sessionUser->localTalker.headset : 0);
  const uint32_t laterIndex = ui::uiSystemInstGetUserIndex();
  const uint32_t laterKey = liveUserGroupGetWorkspace()->users[laterIndex].set != 0 ? liveUserGroupGetSessionKey(laterIndex, inst->key & 0xFF) : 0xFFFFFFFFu;
  liveSessionInstSendMemberFlagB(laterKey, inst->key & 0xFF, sessionUser != nullptr ? sessionUser->localTalker.setting : 0);
}
DETIP_NATIVE(sub_82237630, liveSessionInstHandleMemberReady);

// The member ready broadcast (message 20's answer): for each member of the current session's group in use and added by
// all, the member ready message (19: its session key and member key) sent to every member in use of that group's
// session.
void liveSessionInstSendMemberReady() {
  liveSessionInst_s* current = liveSessionGetWorkspace()->current;
  if (current == nullptr) {
    return;
  }
  liveSessionGroup_s* group = &current->group;
  uint8_t message[2];
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    const uint32_t key = i & 0xFF;
    const liveSessionGroupSlot_s& slot = group->slots[key];
    if (!MemberInUse(slot.member) || slot.addedByAll == 0) {
      continue;
    }
    liveSessionInst_s* inst = group->inst;
    if (inst == nullptr) {
      continue;
    }
    message[1] = static_cast<uint8_t>(key);
    message[0] = static_cast<uint8_t>(inst->key);
    if (!IsConnected(inst)) {
      continue;
    }
    SendToMembers(inst, kMsgMemberReady, kPropertyAckRequired, message, nullptr, 0);
  }
}
DETIP_NATIVE(sub_82237790, liveSessionInstSendMemberReady);

}  // namespace detip::native::live

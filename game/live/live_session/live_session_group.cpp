// live_session_group, native: the groups of a session (stage 1 game/live/live_session/live_session_group.cpp): up to
// four members by key, each a session user with its per session data, and the lookups over the session users that
// belong to them.

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"

namespace detip::native::live {

namespace {

constexpr float kTimerLive = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 0x8204A4A0: a timer above it still runs
constexpr float kRatioOffset = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, 0x820C92DC
constexpr float kRatioScale = -5.0f;                               // 0x821611B4
constexpr float kUsersTimeout = 15.0f;                             // 0x82109684
constexpr float kUserTimeout = 45.0f;                              // 0x820E74E4
constexpr const char16_t* kSlotNameFormat = u"(%d)";               // 0x82119EB4
constexpr uint32_t kUserNameChars = 16;
constexpr uint32_t kUserFlagsHeldBack = kUserLocal | kUserSlot;  // flags that keep the retry timer from running

// What meLiveSessionGroupClear gives back: the user still has references, or it was freed.
constexpr uint32_t kUserReleased = 0x140610;
constexpr uint32_t kUserFreed = 0x140611;

constexpr uint32_t kMsgAddedPlayers = 18;
constexpr uint32_t kMsgMemberLeft = 16;
constexpr uint32_t kMsgMemberInfo = 17;
constexpr uint32_t kObjMsgMemberLeft = 131;
constexpr uint32_t kPropertyAckRequired = 4;
constexpr uint32_t kRemoveNoMember = 0x80140612;

// The member info message (17), 110 bytes, its words big endian at odd offsets: the session key, the member key, the
// 64 bit id, the gamertag (16 characters), the XNADDR, the user index, the slot user, the flags (0x80: the XNADDR is
// sent), whether it joins a private slot, a talker flag, the member's two flags and its NAT type.
constexpr uint32_t kInfoBytes = 110;
constexpr uint32_t kInfoSessionKey = 0;
constexpr uint32_t kInfoMemberKey = 1;
constexpr uint32_t kInfoId = 2;
constexpr uint32_t kInfoName = 10;
constexpr uint32_t kInfoAddress = 42;
constexpr uint32_t kInfoUserIndex = 78;
constexpr uint32_t kInfoSlotUser = 82;
constexpr uint32_t kInfoFlags = 86;
constexpr uint32_t kInfoPrivate = 90;
constexpr uint32_t kInfoTalker = 94;
constexpr uint32_t kInfoValueA = 98;
constexpr uint32_t kInfoValueB = 102;
constexpr uint32_t kInfoNat = 106;
constexpr uint32_t kInfoFlagAddressSent = 0x80;

// The scene message a group sends once when a member leaves (131): the reason, a word, whether the box hosts, and the
// session key and the member key.
struct liveMemberLeftMsg_s {
  obj::objMsg_s header;
  uint32_t reason;
  uint32_t unknown_08;
  uint32_t hosting;
  uint8_t sessionKey;
  uint8_t key;
};

// The reasons a member leaves for that tell the host ten times over: 0x80140607 to 0x80140609, 0x8014060B to
// 0x8014060D and 0x8014061E.
bool TellsHostOfLeaving(uint32_t reason) {
  switch (reason) {
    case 0x80140607:
    case 0x80140608:
    case 0x80140609:
    case 0x8014060B:
    case 0x8014060C:
    case 0x8014060D:
    case 0x8014061E:
      return true;
    default:
      return false;
  }
}

// Whether a session is in state 2, 3 or 4 (the states it sends in), and in state 5, 6 or 7 (leaving), tested in
// retail's order.
bool SessionSending(const liveSessionInst_s* session) {
  const int32_t state = session->mode;
  return state == 2 || state == 4 || state == 3;
}

bool SessionLeaving(const liveSessionInst_s* session) {
  const int32_t state = session->mode;
  return state == 5 || state == 7 || state == 6;
}

liveUserInst_s& LocalUser(uint32_t userIndex) {
  return liveUserGroupGetWorkspace()->users[userIndex];
}

// The session key of a group: the current session's for 101 (100 when there is none).
uint32_t GroupSessionKey(const liveSessionGroup_s* group) {
  return ResolveKey(group->inst->key & 0xFF) & 0xFF;
}

// The member of a key when it is in use, else null.
liveSessionUser_s* MemberInUseOf(liveSessionGroup_s* group, uint32_t key) {
  liveSessionUser_s* member = GroupMember(group, key);
  return MemberInUse(member) ? member : nullptr;
}

// The key of the member in use with this 64 bit id (and, when asked, this slot id), -1 for none or for an id of 0.
uint32_t FindMemberById(liveSessionGroup_s* group, uint64_t id, bool checkSlot, uint32_t slot) {
  if (id == 0) {
    return 0xFFFFFFFFu;
  }
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    const liveSessionUser_s* member = MemberInUseOf(group, i);
    if (member == nullptr || member->id != id) {
      continue;
    }
    if (checkSlot && member->slot != slot) {
      continue;
    }
    return i;
  }
  return 0xFFFFFFFFu;
}

// The user's slot number printed and appended to its name, the name cut short so both fit in 16 characters with the
// end.
void AppendSlotNumber(liveSessionUser_s* user) {
  char16_t buffer[kUserNameChars] = {};
  int32_t length = xapi::lstrlenW(user->name);
  gl::glStringUnicodePrintf(buffer, kUserNameChars, kSlotNameFormat, user->slot);
  const int32_t number = xapi::lstrlenW(buffer);
  for (int32_t total = number + length; total >= static_cast<int32_t>(kUserNameChars); --total) {
    --length;
  }
  if (number != 0) {
    std::memcpy(user->name + length, buffer, static_cast<size_t>(number) * 2);
    length += number;
  }
  user->name[length] = 0;
}

// liveSessionInstIsHostingInst as retail inlines it: no session, a session in state 0, or one this box hosts.
bool IsHosting(const liveSessionInst_s* session) {
  return session == nullptr || session->mode == 0 || session->hosting != 0;
}

// The slot's join overlapped cleared and the session join made (waited on, or with no overlapped); a join neither done
// nor pending asks for the overlapped's extended error. The join kind recorded in the slot when waited on.
void JoinLocal(platform::Handle handle, const uint32_t* users, liveSessionGroupSlot_s* slot, uint32_t wait) {
  std::memset(&slot->overlapped, 0, sizeof(slot->overlapped));
  platform::AsyncResult_s* overlapped = wait != 0 ? &slot->overlapped : nullptr;
  const uint32_t result = platform::online::SessionJoinLocal(handle, 1, users, &slot->privateSlot, overlapped);
  if (result != 0 && result != kErrorIoPending) {
    platform::AsyncGetExtendedError(&slot->overlapped);
  }
  if (wait != 0) {
    slot->join = 1;
  }
}

void JoinRemote(platform::Handle handle, const uint64_t* xuids, liveSessionGroupSlot_s* slot, uint32_t wait) {
  std::memset(&slot->overlapped, 0, sizeof(slot->overlapped));
  platform::AsyncResult_s* overlapped = wait != 0 ? &slot->overlapped : nullptr;
  const uint32_t result = platform::online::SessionJoinRemote(handle, 1, xuids, &slot->privateSlot, overlapped);
  if (result != 0 && result != kErrorIoPending) {
    platform::AsyncGetExtendedError(&slot->overlapped);
  }
  if (wait != 0) {
    slot->join = 2;
  }
}

// The open and filled slot counts of a member's kind of slot moved by one.
void MoveSlotCounts(liveSessionInst_s* current, uint32_t joinedPrivate, int32_t joining) {
  current->slotAllocationDirty = 1;
  current->updateTimer = 0.0f;
  uint32_t& open = joinedPrivate != 0 ? current->privateSlots : current->publicSlots;
  uint32_t& filled = joinedPrivate != 0 ? current->privateFilled : current->publicFilled;
  const uint32_t openCount = open;
  const uint32_t filledCount = filled;
  open = openCount - static_cast<uint32_t>(joining);
  filled = filledCount + static_cast<uint32_t>(joining);
}

}  // namespace

// meLiveSessionGroupReevaluateRemoteUserTotal(group): the count of members in use that are not local users.
void meLiveSessionGroupReevaluateRemoteUserTotal(liveSessionGroup_s* group) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    const liveSessionUser_s* member = group->slots[i].member;
    if (member != nullptr && (member->properties & kUserInUse) != 0 && (member->properties & kUserLocal) == 0) {
      ++total;
    }
  }
  group->remoteUserTotal = total;
}
DETIP_NATIVE(sub_82235CA8, meLiveSessionGroupReevaluateRemoteUserTotal);

// liveSessionGroupIsMemberHeldBy(group, member, key) (name proposed): whether the member in use with a slot of its own
// is held by the member of key (in use, with no slot): the session user of the member's id with no slot lists key for
// the group's session.
uint32_t liveSessionGroupIsMemberHeldBy(liveSessionGroup_s* group, uint32_t member, uint32_t key) {
  liveSessionUser_s* held = MemberInUseOf(group, member);
  if (held == nullptr) {
    return 0;
  }
  liveSessionUser_s* holder = MemberInUseOf(group, key);
  if (holder == nullptr || held->slot == 0 || holder->slot != 0) {
    return 0;
  }
  const liveSessionUser_s* entry = liveSessionEntryFindByKeyAndSlot(&held->id, 0);
  if (entry == nullptr) {
    return 0;
  }
  const int32_t wanted = static_cast<int8_t>(key);
  return static_cast<uint32_t>(wanted) == static_cast<uint8_t>(entry->memberKeys[GroupSessionKey(group)]) ? 1 : 0;
}
DETIP_NATIVE(sub_82235430, liveSessionGroupIsMemberHeldBy);

// liveSessionGroupGetSessionKeyFromId(group, id): the key of the member in use with that 64 bit id, -1 for none.
uint32_t liveSessionGroupGetSessionKeyFromId(liveSessionGroup_s* group, uint64_t id) {
  return FindMemberById(group, id, false, 0);
}
DETIP_NATIVE(sub_822351D8, liveSessionGroupGetSessionKeyFromId);

// liveSessionGroupGetSessionKeyFromIdAndSlot(group, id, slot) (name proposed): the key of the member in use with that
// 64 bit id and slot id, -1 for none.
uint32_t liveSessionGroupGetSessionKeyFromIdAndSlot(liveSessionGroup_s* group, uint64_t id, uint32_t slot) {
  return FindMemberById(group, id, true, slot);
}
DETIP_NATIVE(sub_82235300, liveSessionGroupGetSessionKeyFromIdAndSlot);

// meLiveSessionGroupGenerateUniqueAddresses(group): the members in use listed once per network address: the remote
// ones whose address no listed remote member shares, and those plus the first local one.
void meLiveSessionGroupGenerateUniqueAddresses(liveSessionGroup_s* group) {
  bool localSeen = false;
  group->uniqueRemoteCount = 0;
  group->uniqueCount = 0;
  for (uint32_t key = 0; key < kGroupSlots; ++key) {
    group->uniqueRemoteKeys[key] = -1;
    group->uniqueKeys[key] = -1;
    const liveSessionUser_s* member = MemberInUseOf(group, key);
    if (member == nullptr) {
      continue;
    }
    const bool local = (member->properties & kUserLocal) != 0;
    bool unique = true;
    if (local) {
      unique = !localSeen;
      localSeen = true;
    } else if (static_cast<int32_t>(group->uniqueRemoteCount) > 0) {
      const liveNetworkAddress_s* address = liveSessionGroupGetAddress(group, key);
      for (int32_t j = 0; unique && j < static_cast<int32_t>(group->uniqueRemoteCount); ++j) {
        const liveNetworkAddress_s* other = liveSessionGroupGetAddress(group, static_cast<uint8_t>(group->uniqueRemoteKeys[j]));
        if (liveNetworkAddressAreEqual(address, other) != 0) {
          unique = false;
        }
      }
    }
    if (!unique) {
      continue;
    }
    if (!local) {
      group->uniqueRemoteKeys[group->uniqueRemoteCount] = static_cast<int8_t>(key);
      ++group->uniqueRemoteCount;
    }
    group->uniqueKeys[group->uniqueCount] = static_cast<int8_t>(key);
    ++group->uniqueCount;
  }
}
DETIP_NATIVE(sub_82235B48, meLiveSessionGroupGenerateUniqueAddresses);

// liveSessionGroupFillMemberInfo(key, slot, info) (name proposed): the member info message of a group slot written:
// the session key and member key, the member's id, gamertag (15 characters), flags and fields, and its XNADDR for the
// key when its flags have 0x80 (else zeros).
void liveSessionGroupFillMemberInfo(uint32_t key, const liveSessionGroupSlot_s* slot, uint8_t* info) {
  const uint32_t sessionKey = ResolveKey(key);
  const liveSessionUser_s* member = slot->member;
  info[kInfoSessionKey] = static_cast<uint8_t>(key);
  info[kInfoMemberKey] = static_cast<uint8_t>(slot->key);
  StoreMsgWord(info + kInfoPrivate, slot->privateSlot);
  StoreMsgWord(info + kInfoFlags, member->properties);
  StoreMsgWord(info + kInfoUserIndex, member->valueA);
  StoreMsgWord(info + kInfoSlotUser, member->slot);
  StoreMsgWord(info + kInfoTalker, member->properties & kUserTalker);
  StoreMsgWord(info + kInfoValueA, member->localTalker.headset);
  StoreMsgWord(info + kInfoValueB, member->localTalker.setting);
  StoreMsgWord(info + kInfoNat, member->valueB);
  StoreMsg64(info + kInfoId, member->id);
  char16_t name[kUserNameChars] = {};
  libcmt::wcsncpy_s(name, kUserNameChars, member->name, kUserNameChars - 1);
  for (uint32_t i = 0; i < kUserNameChars; ++i) {
    info[kInfoName + i * 2] = static_cast<uint8_t>(name[i] >> 8);
    info[kInfoName + i * 2 + 1] = static_cast<uint8_t>(name[i]);
  }
  uint8_t* data = info + kInfoAddress;
  if ((LoadMsgWord(info + kInfoFlags) & kInfoFlagAddressSent) == 0) {
    std::memset(data, 0, sizeof(platform::online::XnAddr_s));
    return;
  }
  std::memcpy(data, &member->xboxAddresses[sessionKey & 0xFF], sizeof(platform::online::XnAddr_s));
}
DETIP_NATIVE(sub_822356C8, liveSessionGroupFillMemberInfo);

// liveSessionGroupSendMemberInfo(group, slot, key) (name proposed): the member info of the slot sent (message 17) to
// every other remote member in use whose address differs from the slot member's, through the running session's group
// (session state 2, 3 or 4), when that session holds the member with an address.
void liveSessionGroupSendMemberInfo(liveSessionGroup_s* group, const liveSessionGroupSlot_s* slot, uint32_t key) {
  uint8_t info[kInfoBytes] = {};
  liveSessionGroupFillMemberInfo(key, slot, info);
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    if (static_cast<int32_t>(i) == slot->key) {
      continue;
    }
    const liveSessionUser_s* member = MemberInUseOf(group, i);
    if (member == nullptr || (member->properties & kUserLocal) != 0) {
      continue;
    }
    const liveNetworkAddress_s* address = liveSessionGroupGetAddress(group, i);
    const uint32_t sessionKey = ResolveKey(key) & 0xFF;
    const liveNetworkAddress_s* slotAddress = sessionKey < kSessionKeys ? &slot->member->addresses[sessionKey] : nullptr;
    if (slotAddress != nullptr && slotAddress->addressSet != 0 && liveNetworkAddressAreEqual(address, slotAddress) != 0) {
      continue;
    }
    liveSessionInst_s* session = group->inst;
    if (session == nullptr) {
      continue;
    }
    const int32_t state = session->mode;
    if (state != 2 && state != 4 && state != 3) {
      continue;
    }
    liveSessionGroup_s* sessionGroup = &session->group;
    if (MemberInUseOf(sessionGroup, i) == nullptr) {
      continue;
    }
    const liveNetworkAddress_s* target = liveSessionGroupGetAddress(sessionGroup, i);
    if (target == nullptr) {
      continue;
    }
    liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgMemberInfo, kPropertyAckRequired, info, nullptr, 0, target, 0, 1, 0, 0);
  }
}
DETIP_NATIVE(sub_82235D80, liveSessionGroupSendMemberInfo);

// liveSessionGroupRemoveByKeyOrAddress(group, key, address, reason) (name proposed): the member of key (or, for a key
// below 0, of the address) removed, with the members it holds when it holds no slot of its own; 0 when there is no
// such member, else what liveSessionGroupRemove returns.
uint32_t liveSessionGroupRemoveByKeyOrAddress(liveSessionGroup_s* group, uint32_t key, const liveNetworkAddress_s* address, uint32_t reason) {
  uint32_t sessionKey = key;
  if (!(static_cast<int8_t>(key) > -1)) {
    sessionKey = liveSessionGroupGetSessionKeyFromAddress(group, address);
  }
  if (static_cast<int8_t>(sessionKey) <= -1) {
    return 0;
  }
  const liveSessionUser_s* member = GroupMember(group, sessionKey);
  if (member == nullptr) {
    return 0;
  }
  if (member->slot == 0) {
    for (uint32_t other = 0; other < kGroupSlots; ++other) {
      if (liveSessionGroupIsMemberHeldBy(group, other & 0xFF, sessionKey) != 0) {
        liveSessionGroupRemove(group, other & 0xFF, reason);
      }
    }
  }
  return liveSessionGroupRemove(group, sessionKey, reason);
}
DETIP_NATIVE(sub_82234858, liveSessionGroupRemoveByKeyOrAddress);

// liveSessionGroupRemoveAll(group, reason): every member in use removed.
void liveSessionGroupRemoveAll(liveSessionGroup_s* group, uint32_t reason) {
  for (int32_t i = 0; i < static_cast<int32_t>(kGroupSlots); ++i) {
    const uint32_t key = static_cast<uint32_t>(i);
    const liveSessionUser_s* member = GroupMember(group, key);
    if (member != nullptr && (member->properties & kUserInUse) != 0) {
      liveSessionGroupRemove(group, key, reason);
    }
  }
}
DETIP_NATIVE(sub_82234E78, liveSessionGroupRemoveAll);

// liveSessionGroupGetSessionKeyFromAddress(group, address): the key of the member in use whose network address equals
// the given one (each with its own set), -2 when none does or the address is not set.
uint32_t liveSessionGroupGetSessionKeyFromAddress(liveSessionGroup_s* group, const liveNetworkAddress_s* address) {
  uint32_t found = 0xFFFFFFFEu;
  if (address == nullptr || address->addressSet == 0) {
    return found;
  }
  bool done = false;
  for (uint32_t key = 0; key < kGroupSlots && !done; ++key) {
    const liveSessionUser_s* member = GroupMember(group, key);
    if (member == nullptr || (member->properties & kUserInUse) == 0) {
      continue;
    }
    const liveNetworkAddress_s* memberAddress = liveSessionGroupGetAddress(group, key);
    if (memberAddress == nullptr || memberAddress->addressSet == 0) {
      continue;
    }
    if (liveNetworkAddressAreEqual(address, memberAddress) != 0) {
      found = key;
      done = true;
    }
  }
  return found;
}
DETIP_NATIVE(sub_82235118, liveSessionGroupGetSessionKeyFromAddress);

// liveSessionGroupGetAddress(group, key): the member's network address for its session's key. Retail returns the
// address at that offset from no member too; natively a missing member, or a group with no session key, has none.
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key) {
  const uint32_t sessionKey = GroupSessionKey(group);
  liveSessionUser_s* member = GroupMember(group, key);
  if (member == nullptr || sessionKey >= kSessionKeys) {
    return nullptr;
  }
  return &member->addresses[sessionKey];
}
DETIP_NATIVE(sub_82235540, liveSessionGroupGetAddress);

// liveSessionGroupGetSessionEntry(group, key) (name proposed): the member's XNADDR for its session's key (null as
// liveSessionGroupGetAddress).
platform::online::XnAddr_s* liveSessionGroupGetSessionEntry(liveSessionGroup_s* group, uint32_t key) {
  const uint32_t sessionKey = GroupSessionKey(group);
  liveSessionUser_s* member = GroupMember(group, key);
  if (member == nullptr || sessionKey >= kSessionKeys) {
    return nullptr;
  }
  return &member->xboxAddresses[sessionKey];
}
DETIP_NATIVE(sub_822355A8, liveSessionGroupGetSessionEntry);

// liveSessionGroupFindFreeSlotId(group) (name proposed): the lowest slot id of 1 to 3 that no local slot member in use
// holds, -1 when all are taken.
int32_t liveSessionGroupFindFreeSlotId(liveSessionGroup_s* group) {
  uint32_t found = 0xFFFFFFFFu;
  for (uint32_t id = 1; id <= 3; ++id) {
    if (found != 0xFFFFFFFFu) {
      return static_cast<int32_t>(found);
    }
    bool free = true;
    for (uint32_t i = 0; i < kGroupSlots && free; ++i) {
      const liveSessionUser_s* member = GroupMember(group, i);
      if (member == nullptr || (member->properties & kUserInUse) == 0) {
        continue;
      }
      const uint32_t flags = member->properties;
      if ((flags & kUserLocal) != 0 && (flags & kUserSlot) != 0 && member->slot == id) {
        free = false;
      }
    }
    if (free) {
      found = id;
    }
  }
  return static_cast<int32_t>(found);
}
DETIP_NATIVE(sub_82235610, liveSessionGroupFindFreeSlotId);

// liveSessionEntryFindByKeyAndSlot(id, slot) (name proposed): the first session user with that id and slot, null for
// none.
liveSessionUser_s* liveSessionEntryFindByKeyAndSlot(const uint64_t* id, uint32_t slot) {
  for (ds::dsLinkedListNode_s* node = liveSessionUsersGetWorkspace()->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    liveSessionUser_s* entry = OwnerOf<liveSessionUser_s>(node);
    if (liveSessionUserIsId(entry, id) != 0 && slot == entry->slot) {
      return entry;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8223C688, liveSessionEntryFindByKeyAndSlot);

// liveSessionEntryFindMember(member, key, after) (name proposed): the first session user in use after `after` (from
// the first with none) that has the address in the session of key (101 the current one); null for none or when there
// is no current session.
liveSessionUser_s* liveSessionEntryFindMember(const liveNetworkAddress_s* member, uint32_t key, liveSessionUser_s* after) {
  key = ResolveKey(key);
  if ((key & 0xFF) == kSessionKeyNone) {
    return nullptr;
  }
  ds::dsLinkedListNode_s* node = after == nullptr ? static_cast<ds::dsLinkedListNode_s*>(liveSessionUsersGetWorkspace()->sentinel.nextPtr) : static_cast<ds::dsLinkedListNode_s*>(after->link.nextPtr);
  for (; node != nullptr; node = node->nextPtr) {
    liveSessionUser_s* entry = OwnerOf<liveSessionUser_s>(node);
    if ((entry->properties & kUserInUse) != 0 && liveSessionUserHasAddress(entry, key, member) != 0) {
      return entry;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8223C708, liveSessionEntryFindMember);

// liveSessionEntryFindMemberInActiveSessions(member, unused, after) (name proposed): liveSessionEntryFindMember in each
// of the two session instances that is not inactive, the first found.
liveSessionUser_s* liveSessionEntryFindMemberInActiveSessions(const liveNetworkAddress_s* member, uint32_t unused, liveSessionUser_s* after) {
  liveSessionUser_s* found = nullptr;
  if (member->addressSet == 0) {
    return found;
  }
  for (uint32_t key = 0; key < kSessionKeys && found == nullptr; ++key) {
    if (liveSessionInstIsInactive(key & 0xFF) == 0) {
      found = liveSessionEntryFindMember(member, key & 0xFF, after);
    }
  }
  return found;
}
DETIP_NATIVE(sub_8223C7C8, liveSessionEntryFindMemberInActiveSessions);

// liveSessionUserUpdateQuality(user) (name proposed): a user in use counts its timers down by the frame's seconds (the
// retry timer only while the live module ticks and the user is neither local nor a slot user). Once its retry timer
// has run out it gives 0. When its sample timer runs out the user adds a sample of how well its packets in flight keep
// up with those sent (1 - 5 x (ratio - 0.2), held to 0..1) to its third set, restarts the timer at 1 and takes as its
// quality the lowest mean of its three sets. Otherwise 1.
uint32_t liveSessionUserUpdateQuality(liveSessionUser_s* user) {
  const uint32_t flags = user->properties;
  if ((flags & kUserInUse) == 0) {
    return 1;
  }
  if (liveMainGetWorkspace()->tickEnabled != 0 && (flags & kUserFlagsHeldBack) == 0) {
    CountDown(user->timerA);
  }
  if (!(user->timerA > kTimerLive)) {
    return 0;
  }
  CountDown(user->timerB);
  if (!(user->timerB < kTimerLive)) {
    return 1;
  }
  float sample = 1.0f;
  user->timerB = sample;
  float ratio = 0.0f;
  const uint32_t countA = user->packetsLast;
  if (countA != 0) {
    ratio = static_cast<float>(user->packetsInFlight) / static_cast<float>(countA);
  }
  const float scaled = (ratio - kRatioOffset) * kRatioScale;
  if (!(scaled > sample)) {
    sample = std::max(0.0f, scaled);
  }
  liveSessionUserAddSample(&user->stats[2], sample);
  const float second = user->stats[1].mean;
  const float first = user->stats[0].mean;
  user->quality = second;
  if (first < second) {
    user->quality = first;
  }
  const float third = user->stats[2].mean;
  user->quality = std::min(user->quality, third);
  return 1;
}
DETIP_NATIVE(sub_8223C838, liveSessionUserUpdateQuality);

// liveSessionUserCreate(flags, id, name, valueA, xnaddr, key, memberKey, slot, valueB) (name proposed): the session user
// with the id and slot, made when there is none: in use with the flags (and as a slot user for a slot), its id, slot
// and values, its timers and sample sets started, and its name (a slot user of a session that is not running or that
// this box hosts gets its slot number appended, within 16 characters). A local user is also the list's local one; it
// becomes a local talker when the session lets it talk, a remote user that already is one gets its remote talker.
// Either way it is added to the session of the key, gains a reference and the users' counts are redone.
liveSessionUser_s* liveSessionUserCreate(uint32_t flags, const uint64_t* id, const char16_t* name, uint32_t valueA, const platform::online::XnAddr_s* a, uint32_t key, uint32_t b, uint32_t slot, uint32_t valueB) {
  liveSessionInst_s* session = SessionInst(key);
  liveSessionUser_s* user = liveSessionEntryFindByKeyAndSlot(id, slot);
  if (user != nullptr) {
    liveSessionUserAdd(user, flags, key, a, b);
  } else {
    liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
    user = liveSessionUserAlloc();
    if (!users->local && (flags & kUserLocal) != 0) {
      users->local = user;
    }
    users->timer = kUsersTimeout;
    user->properties = flags | kUserInUse;
    if (slot != 0) {
      user->properties = flags | kUserInUse | kUserSlot;
    }
    user->id = *id;
    user->valueA = valueA;
    user->slot = slot;
    user->valueB = valueB;
    user->timerA = kUserTimeout;
    user->timerB = 1.0f;
    user->quality = 1.0f;
    user->remoteQuality = 1.0f;
    const bool appendSlot = slot != 0 && (session == nullptr || session->mode == 0 || session->hosting != 0);
    libcmt::wcsncpy_s(user->name, kUserNameChars, name, kUserNameChars - 1);
    if (appendSlot) {
      AppendSlotNumber(user);
    }
    liveSessionUserHeardFrom(user);
    user->pingTime = 0;
    for (liveSessionUserStats_s& stats : user->stats) {
      stats.mean = 1.0f;
      stats.index = 0;
      for (float& sample : stats.samples) {
        sample = 1.0f;
      }
    }
    liveSessionUserAdd(user, flags, key, a, b);
    if ((flags & kUserLocal) != 0) {
      user->inSession[0] = 1;
      user->inSession[1] = 1;
      // Retail quirk: the session is read without a check, so with none its first word comes from address 0.
      const uint32_t network = session != nullptr ? session->network : 0;
      if (user->slot == 0 && liveVoiceManagerUserCanTalk(network, user->valueA) != 0) {
        user->properties |= kUserTalker;
        liveVoiceLocalTalkerAdd(&user->localTalker, user, valueA);
      }
    } else if ((user->properties & kUserTalker) != 0) {
      liveVoiceAddRemoteTalker(&user->remoteTalker, user);
    }
  }
  ++user->refCount;
  liveSessionUserRecount();
  return user;
}
DETIP_NATIVE(sub_8223C9E0, liveSessionUserCreate);

// meLiveSessionGroupClear(user, key): the user lets go of the session of the key: its acks for the key's address
// dropped, and its address, XNADDR, member key and voice flag for the key cleared. When that was its last reference the
// user also stops being the list's local one, loses its talker (local or remote) from the voice manager, is cleared,
// unlinked and freed (0x140611); otherwise it stays (0x140610). The users' counts are redone either way.
uint32_t meLiveSessionGroupClear(liveSessionUser_s* user, uint32_t key) {
  const uint32_t index = key & 0xFF;
  const uint32_t references = user->refCount - 1;
  user->refCount = references;
  liveNetworkAddress_s* address = &user->addresses[index];
  liveMsgsAcksRemoveAcksForPlayer(address);
  if (references == 0) {
    liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
    if (users->local == user) {
      users->local = nullptr;
    }
    const uint32_t flags = user->properties;
    if ((flags & kUserTalker) != 0) {
      liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
      if ((flags & kUserLocal) != 0) {
        liveVoiceLocalTalkerRemove(&user->localTalker, manager->engine);
        --manager->localTalkerCount;
      } else {
        liveVoiceRemoteTalkerRemove(&user->remoteTalker, manager->engine);
        --manager->remoteTalkerCount;
      }
    }
    user->valueB = 0;
    user->properties = 0;
    user->name[0] = 0;
    user->valueA = 0xFFFFFFFFu;
  }
  user->memberKeys[index] = -1;
  std::memset(address, 0, sizeof(*address));
  std::memset(&user->xboxAddresses[index], 0, sizeof(platform::online::XnAddr_s));
  user->inSession[index] = 0;
  if (references != 0) {
    liveSessionUserRecount();
    return kUserReleased;
  }
  Unlink(&user->link);
  liveMemFree(user);
  liveSessionUserRecount();
  return kUserFreed;
}
DETIP_NATIVE(sub_8223CD50, meLiveSessionGroupClear);

// liveSessionGroupRefreshAllAddedPlayers(group): which slots of the group are in use, and for every slot in use of a
// session this box hosts (or one not running), which members are local users. Then every local member tells the
// session's host (message 18) the group's session key, its own member key and the slots in use, while the session is a
// multiplayer game this box does not host, in state 2, 3 or 4. Retail reads the session's fields before its null
// test; natively no session sends nothing.
void liveSessionGroupRefreshAllAddedPlayers(liveSessionGroup_s* group) {
  uint8_t message[8] = {};
  message[0] = static_cast<uint8_t>(group->inst->key);
  for (uint32_t i = 0; i < kGroupSlots; ++i) {
    if (MemberInUseOf(group, i) == nullptr) {
      message[2 + i] = 0;
      continue;
    }
    message[2 + i] = 1;
    const liveSessionInst_s* session = group->inst;
    if (session != nullptr && session->mode != 0 && session->hosting == 0) {
      continue;
    }
    for (uint32_t j = 0; j < kGroupSlots; ++j) {
      const liveSessionUser_s* member = MemberInUseOf(group, j);
      if (member != nullptr && (member->properties & kUserLocal) != 0) {
        group->slots[i].localFlags[j] = 1;
      }
    }
  }
  for (uint32_t k = 0; k < kGroupSlots; ++k) {
    const liveSessionUser_s* member = MemberInUseOf(group, k);
    if (member == nullptr || (member->properties & kUserLocal) == 0) {
      continue;
    }
    const uint32_t key = ResolveKey(message[0]) & 0xFF;
    liveSessionInst_s* session = group->inst;
    if (session == nullptr) {
      continue;
    }
    const int32_t state = session->mode;
    message[1] = static_cast<uint8_t>(key < kSessionKeys ? member->memberKeys[key] : -1);
    if (state == 0 || session->isMultiplayerGame == 0 || session->hosting != 0) {
      continue;
    }
    if (state == 2 || state == 4 || state == 3) {
      meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, &session->hostAddress, 1, kMsgAddedPlayers, kPropertyAckRequired, message, nullptr, 0, 0);
    }
  }
}
DETIP_NATIVE(sub_82234EE8, liveSessionGroupRefreshAllAddedPlayers);

// liveSessionGroupAdd(group, key, flags, xuid, gamertag, userIndex, slotUser, xnaddr, wait, _, private, _, nat): a
// member made (liveSessionUserCreate) into the slot of key, or the first free slot for a key below 0, and joined to the
// online session, locally for a local user or remotely. Then the group's lists are rebuilt, the session's member added
// callback runs and the member's info goes out. Returns the slot's key. Retail writes before the first slot when all
// four are taken; natively nobody is added and -1 comes back.
uint32_t liveSessionGroupAdd(liveSessionGroup_s* group, uint32_t key, uint32_t flags, const uint64_t* xuid, const char16_t* gamertag, uint32_t userIndex, uint32_t slotUser, const platform::online::XnAddr_s* xnaddr, uint32_t wait, uint32_t unused9, uint32_t privateSlot, const liveNetworkAddress_s* unused11, uint32_t nat) {
  liveSessionInst_s* session = group->inst;
  const uint32_t sessionKey = session->key & 0xFF;
  const platform::Handle handle = session->handle;
  const uint32_t kind = session->network;
  uint32_t slotKey = key;
  if (!(static_cast<int8_t>(key) > -1)) {
    slotKey = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < kGroupSlots; ++i) {
      const liveSessionUser_s* member = GroupMember(group, i);
      if (member == nullptr || (member->properties & kUserInUse) == 0) {
        slotKey = i;
        break;
      }
    }
  }
  liveSessionGroupSlot_s* slot = GroupSlot(group, slotKey);
  if (slot == nullptr) {
    return slotKey;
  }
  slot->key = static_cast<int8_t>(slotKey);
  slot->privateSlot = privateSlot;
  slot->join = 0;
  std::memset(&slot->overlapped, 0, sizeof(slot->overlapped));
  if (slotUser != 0) {
    flags |= kUserSlot;
  }
  const bool local = (flags & kUserLocal) != 0;
  const uint32_t natType = local ? static_cast<uint32_t>(liveSessionGetNatType()) : nat;
  slot->member = liveSessionUserCreate(flags, xuid, gamertag, userIndex, xnaddr, sessionKey, static_cast<uint8_t>(slot->key), slotUser, natType);

  if (IsHosting(group->inst)) {
    for (uint32_t i = 0; i < kGroupSlots; ++i) {
      const liveSessionUser_s* member = group->slots[i].member;
      uint32_t& localFlag = group->slots[slot->key].localFlags[i];
      if (member == nullptr || (member->properties & kUserInUse) == 0) {
        localFlag = 0;
        continue;
      }
      group->slots[i].addedByAll = 0;
      localFlag = (group->slots[i].member->properties & kUserLocal) != 0 ? 1u : 0u;
    }
    MoveSlotCounts(group->inst, slot->privateSlot, 1);
    liveSessionInstRefreshFlags(group->inst);
  }

  if (local) {
    liveUserInst_s& user = LocalUser(userIndex);
    if (user.set != 0 && slotUser == 0) {
      const uint32_t resolved = ResolveKey(sessionKey) & 0xFF;
      user.sessionKey[resolved] = slot->key;
      user.member = slot->member;
    }
    if (kind == kNetworkLive) {
      liveSessionUser_s* member = slot->member;
      if (LocalUser(member->valueA).set != 0) {
        JoinLocal(handle, &member->valueA, slot, wait);
      }
    }
  } else if (kind == kNetworkLive) {
    JoinRemote(handle, xuid, slot, wait);
  }

  ++group->addCount;
  meLiveSessionGroupReevaluateRemoteUserTotal(group);
  meLiveSessionGroupGenerateUniqueAddresses(group);
  group->slots[slot->key].ownAdded = 0;
  liveSessionGetWorkspace()->memberAddedFn(group->inst, group, static_cast<uint8_t>(slot->key), gamertag, slotUser);
  group->inst->slotAllocationDirty = 1;
  liveSessionGroupRefreshAllAddedPlayers(group);
  if (IsHosting(group->inst)) {
    liveSessionGroupSendMemberInfo(group, slot, sessionKey);
  }
  liveVoiceRefreshRemoteTalkers();
  return static_cast<uint8_t>(slot->key);
}
DETIP_NATIVE(sub_822343D8, liveSessionGroupAdd);

// liveSessionGroupRemove(group, key, reason): the member of key taken out. When this box hosts the session, the
// session group's unique remote boxes (and for some reasons the member, ten times) are told first. The session's
// member removed callback runs, the slot counts and the local user's or remote online session membership are undone,
// the slot's local flags cleared and the member released (meLiveSessionGroupClear's result is returned, 0x80140612
// with no member). The group's lists are rebuilt and, once per group, every scene controller hears of it (message 131)
// when the member was the host, the host is gone or no remote user is left.
uint32_t liveSessionGroupRemove(liveSessionGroup_s* group, uint32_t key, uint32_t reason) {
  uint8_t message[9] = {};
  uint32_t result = kRemoveNoMember;
  liveSessionInst_s* session = group->inst;
  const uint32_t sessionKey = session->key & 0xFF;
  const uint32_t kind = session->network;
  if (IsHosting(session)) {
    for (uint32_t i = 1; i <= 4; ++i) {
      message[i] = 0xFF;
    }
    message[0] = static_cast<uint8_t>(sessionKey);
    message[1] = static_cast<uint8_t>(key);
    StoreMsgWord(message + 5, reason);
    if (session != nullptr && SessionSending(session)) {
      liveSessionGroup_s* sessionGroup = &session->group;
      const int32_t count = static_cast<int32_t>(sessionGroup->uniqueRemoteCount);
      for (int32_t i = 0; i < count; ++i) {
        const uint32_t remote = static_cast<uint8_t>(sessionGroup->uniqueRemoteKeys[i]);
        if (MemberInUseOf(sessionGroup, remote) == nullptr) {
          continue;
        }
        const liveNetworkAddress_s* address = liveSessionGroupGetAddress(sessionGroup, remote);
        if (address != nullptr) {
          liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgMemberLeft, kPropertyAckRequired, message, nullptr, 0, address, 0, 1, 0, 0);
        }
      }
    }
    if (TellsHostOfLeaving(reason)) {
      for (int32_t i = 10; i != 0; --i) {
        liveSessionInst_s* current = group->inst;
        if (current != nullptr && SessionSending(current) && static_cast<int8_t>(key) != -1) {
          meLiveSessionGroupSendToSingleBox(current, key, nullptr, 1, kMsgMemberLeft, 0, message, nullptr, 0, 1);
        }
      }
    }
  }

  const int32_t index = static_cast<int8_t>(key);
  liveSessionGroupSlot_s* slot = GroupSlot(group, key);
  liveSessionUser_s* removed = slot != nullptr ? static_cast<liveSessionUser_s*>(slot->member) : nullptr;
  if (removed != nullptr && index > -1 && (removed->properties & kUserInUse) != 0) {
    liveSessionGetWorkspace()->memberRemovedFn(group->inst, key, reason);
    --group->addCount;
    liveSessionInst_s* current = group->inst;
    if (IsHosting(current)) {
      MoveSlotCounts(current, slot->privateSlot, -1);
      liveSessionInstRefreshFlags(group->inst);
    }
    liveSessionUser_s* member = slot->member;
    if ((member->properties & kUserLocal) != 0) {
      const uint32_t userIndex = member->valueA;
      if (kind == kNetworkLive) {
        liveSessionInst_s* live = group->inst;
        if (!SessionLeaving(live) && LocalUser(member->valueA).set != 0) {
          platform::online::SessionLeaveLocal(live->handle, 1, &member->valueA, nullptr);
        }
      }
      liveUserInst_s& user = LocalUser(userIndex);
      user.sessionKey[ResolveKey(sessionKey) & 0xFF] = -1;
      user.member = nullptr;
    } else if (kind == kNetworkLive) {
      liveSessionInst_s* live = group->inst;
      if (!SessionLeaving(live)) {
        platform::online::SessionLeaveRemote(live->handle, 1, &member->id, nullptr);
      }
    }
    slot->addedByAll = 0;
    for (uint32_t i = 0; i < kGroupSlots; ++i) {
      if (IsHosting(group->inst)) {
        slot->localFlags[i] = 0;
      }
      slot->localFlags[i] = 0;  // the same word again, as retail stores it through the slot
    }
    result = meLiveSessionGroupClear(slot->member, sessionKey);
    slot->member = nullptr;
  }

  meLiveSessionGroupGenerateUniqueAddresses(group);
  meLiveSessionGroupReevaluateRemoteUserTotal(group);
  if (group->leftSent != 0) {
    return result;
  }
  liveSessionInst_s* current = group->inst;
  const uint32_t remoteAdded = group->addCount - group->remoteUserTotal;
  const int32_t hostKey = current->hostKey;  // retail quirk: read with no session test
  if (index == hostKey || MemberInUseOf(group, static_cast<uint32_t>(hostKey)) == nullptr || remoteAdded == 0) {
    liveMemberLeftMsg_s msg{};
    obj::objMsgInit(&msg.header, kObjMsgMemberLeft);
    msg.reason = reason;
    msg.unknown_08 = 0;
    const liveSessionInst_s* live = group->inst;
    msg.hosting = live == nullptr || live->mode == 0 ? 1u : static_cast<uint32_t>(live->hosting);
    msg.sessionKey = static_cast<uint8_t>(sessionKey);
    msg.key = static_cast<uint8_t>(key);
    app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
    group->leftSent = 1;
  }
  return result;
}
DETIP_NATIVE(sub_82234920, liveSessionGroupRemove);

// liveSessionGroupHandleMemberList(info, sender): a member info message (17) from sender: unless the session already
// has the member in use, it is added with the id, name and XNADDR sent (or looked up from the sender) and marked local
// when that XNADDR is this box's. Then the session tells the new member the signed in user's two member flags.
void liveSessionGroupHandleMemberList(const uint8_t* info, const liveNetworkAddress_s* sender) {
  const uint32_t sessionKey = info[kInfoSessionKey];
  liveSessionInst_s* current = liveSessionGetWorkspace()->current;
  liveSessionInst_s* inst = SessionInst(sessionKey);
  if (inst == nullptr) {
    return;
  }
  liveSessionGroup_s* group = &inst->group;
  const uint32_t memberKey = info[kInfoMemberKey];
  if (static_cast<int8_t>(memberKey) > -1 && MemberInUseOf(group, memberKey) != nullptr) {
    return;
  }
  const uint64_t id = LoadMsg64(info + kInfoId);
  platform::online::XnAddr_s address{};
  if ((LoadMsgWord(info + kInfoFlags) & kInfoFlagAddressSent) != 0) {
    std::memcpy(&address, info + kInfoAddress, sizeof(address));
  } else {
    platform::online::InAddrToXnAddr(sender->address.address, &address, current != nullptr ? &current->info.sessionId : nullptr);
  }
  uint32_t flags = LoadMsgWord(info + kInfoSlotUser) != 0 ? kUserSlot : 0u;
  if (LoadMsgWord(info + kInfoTalker) != 0) {
    flags |= kUserTalker;
  }
  platform::online::XnAddr_s own{};
  while (platform::online::GetTitleXnAddr(&own) == 0) {
  }
  if (std::memcmp(own.bytes, info + kInfoAddress, sizeof(own.bytes)) == 0) {
    flags |= kUserLocal;
  }
  char16_t name[kUserNameChars];
  for (uint32_t i = 0; i < kUserNameChars; ++i) {
    name[i] = static_cast<char16_t>((info[kInfoName + i * 2] << 8) | info[kInfoName + i * 2 + 1]);
  }
  liveSessionGroupAdd(group, memberKey, flags, &id, name, LoadMsgWord(info + kInfoUserIndex), LoadMsgWord(info + kInfoSlotUser), &address, 0, 0, LoadMsgWord(info + kInfoPrivate), sender, LoadMsgWord(info + kInfoNat));
  liveSessionUser_s* member = GroupMember(group, memberKey);
  member->remoteTalker.flagA = LoadMsgWord(info + kInfoValueA);
  member->remoteTalker.flagB = LoadMsgWord(info + kInfoValueB);
  const uint32_t signedIn = ui::uiSystemInstGetUserIndex();
  uint32_t userKey = 0xFFFFFFFFu;
  if (LocalUser(signedIn).set != 0) {
    userKey = liveUserGroupGetSessionKey(signedIn, inst->key & 0xFF);
  }
  if (static_cast<int8_t>(userKey) == -1) {
    return;
  }
  const liveSessionUser_s* local = GroupMember(group, userKey);
  if (local == nullptr) {
    return;
  }
  liveSessionInstSendMemberFlagA(userKey, inst->key & 0xFF, local->localTalker.headset);
  liveSessionInstSendMemberFlagB(userKey, inst->key & 0xFF, local->localTalker.setting);
}
DETIP_NATIVE(sub_82235858, liveSessionGroupHandleMemberList);

}  // namespace detip::native::live

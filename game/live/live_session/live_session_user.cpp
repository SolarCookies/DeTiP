// live_session_user, native: the machines' users in the sessions (stage 1 game/live/live_session/live_session_user.cpp):
// their per session flags and addresses, their ping statistics, and their state when heard from; and the tick of a
// user list request the source map files here.

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr float kRetryInSession = 15.0f;                          // 82109684
constexpr float kRetryOther = 45.0f;                              // 820E74E4
constexpr float kOneSixth = std::bit_cast<float>(0x3E2AAAABu);    // 821611DC
constexpr uint32_t kSequenceStart = 2;
constexpr uint32_t kPacketBits = 1024;
constexpr uint32_t kPacketBytes = 128;

// The user list request's states: 0 idle, 1 to 3 querying, 4 failed, 5 done.
constexpr int32_t kRequestIdle = 1;
constexpr int32_t kRequestQuerying = 3;
constexpr int32_t kRequestFailed = 4;
constexpr int32_t kRequestDone = 5;

// The request moved to `state`, as the tick inlines its part of meLiveSupportRequestSetMode: nothing when it is there
// already; leaving state 1 copies each result's name into the request first.
void SetRequestState(liveSupportRequest_s* request, int32_t state) {
  const int32_t now = request->state;
  if (now == state) {
    return;
  }
  if (now == kRequestIdle) {
    platform::online::UserListResults_s* results = request->results;
    for (uint32_t index = 0; index < results->count; ++index) {
      const char16_t* name = results->entries[index].name;
      libcmt::wcsncpy_s(request->names[index], kSupportRequestNameChars, name, kSupportRequestNameChars - 1);
    }
  }
  request->state = state;
}

// A query that finished: its result read from the overlapped, done on success, failed (with the extended error) else.
void FinishRequest(liveSupportRequest_s* request) {
  const uint32_t result = platform::AsyncGetResult(&request->overlapped, nullptr, 0);
  request->result = result;
  if (result == 0) {
    SetRequestState(request, kRequestDone);
    return;
  }
  request->result = platform::AsyncGetExtendedError(&request->overlapped);
  SetRequestState(request, kRequestFailed);
}

// Whether a user shares an address with a machine already counted: for each session key it is a member of, the four
// address bytes and the port of its address against each counted machine's with an address set.
bool SharesMachine(const liveSessionUser_s* user) {
  const liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
  const uint32_t counted = users->machineCount;
  for (uint32_t index = 0; index < kSessionKeys; ++index) {
    const uint32_t key = ResolveKey(index) & 0xFF;
    if (!(user->memberKeys[key] > -1)) {
      continue;
    }
    const liveNetworkAddress_s& mine = user->addresses[key];
    for (int32_t slot = 0; slot < static_cast<int32_t>(counted); ++slot) {
      const liveNetworkAddress_s& theirs = users->machines[slot]->addresses[key];
      if (theirs.addressSet == 0) {
        continue;
      }
      uint32_t byte = 0;
      while (byte < 4 && theirs.address.address[byte] == mine.address.address[byte]) {
        ++byte;
      }
      if (byte == 4 && mine.address.port == theirs.address.port) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace

// liveSupportRequest_meTick(request): one step of a user list request. Idle (0), it starts what it asks for: a query
// (2), or a move to state 1 or 2. Querying (1 to 3), it waits on the overlapped (states 2 and 3 pump the system
// message while it is pending) and finishes. Always 0.
uint32_t liveSupportRequest_meTick(liveSupportRequest_s* request) {
  const uint32_t state = static_cast<uint32_t>(request->state);
  if (state > 3) {
    return 0;
  }
  switch (state) {
    case 0: {
      const uint32_t ask = request->value;
      if (ask < 1) {
        meLiveSupportRequestSetMode(request, 1);
      } else if (ask == 1) {
        meLiveSupportRequestSetMode(request, 2);
      } else if (ask < 3) {
        request->state = kRequestQuerying;
        request->result = platform::online::UserListQuery3(request->user, request->queryKey, request->size, request->results, 20, request->queryOut, &request->overlapped);
      }
      return 0;
    }
    case 1:
      if (request->overlapped.internalLow != kErrorIoPending) {
        FinishRequest(request);
      }
      return 0;
    default:
      if (request->overlapped.internalLow == kErrorIoPending) {
        request->result = platform::online::UserListPump(&request->overlapped, &request->pumpOut, 0, 0);
        return 0;
      }
      FinishRequest(request);
      return 0;
  }
}
DETIP_NATIVE(sub_8223DA48, liveSupportRequest_meTick);

// liveSessionUserAlloc(): a new session user from the process heap, its timers and statistics set, linked at the end
// of the users' list, with a record of its packets in flight.
liveSessionUser_s* liveSessionUserAlloc() {
  liveSessionUser_s* user = static_cast<liveSessionUser_s*>(liveMemAlloc(sizeof(liveSessionUser_s)));
  user->refCount = 0;
  user->unknown_DB9C = 0;
  user->timerA = kRetryOther;
  user->ticked = 0;
  user->timerB = 1.0f;
  user->valueA = 0xFFFFFFFFu;
  user->quality = 1.0f;
  user->remoteQuality = 1.0f;
  user->properties = 0;
  user->valueB = 0;
  user->name[0] = 0;
  user->id = 0;
  for (uint32_t key = 0; key < kSessionKeys; ++key) {
    user->memberKeys[key] = -1;
    std::memset(&user->addresses[key], 0, sizeof(liveNetworkAddress_s));
    std::memset(&user->xboxAddresses[key], 0, sizeof(platform::online::XnAddr_s));
    user->inSession[key] = 0;
  }
  user->link.prevPtr = nullptr;
  user->link.nextPtr = nullptr;
  Append(&liveSessionUsersGetWorkspace()->sentinel, &user->link);
  liveSessionUserPacketRecord_s* record = static_cast<liveSessionUserPacketRecord_s*>(gl::glMemAllocCleared(sizeof(liveSessionUserPacketRecord_s)));
  if (record != nullptr) {
    record->bits = kPacketBits;
    record->size = kPacketBytes;
    record->bytes = record->storage;
  }
  user->packets = record;
  // Retail quirk: without a record the clear reads its size and buffer from guest addresses 4 and 8.
  if (record != nullptr) {
    std::memset(record->bytes, 0, record->size);
  }
  user->packetsWrapped = 0;
  user->packetsLast = 0;
  user->packetsInFlight = 0;
  for (uint32_t i = 0; i < kUserMsgIds; ++i) {
    user->sequences[i][0] = kSequenceStart;
    user->sequences[i][1] = kSequenceStart;
  }
  for (uint32_t i = 0; i < kUserMsgIds; ++i) {
    liveSessionUserSequenceRecord_s& channel = user->records[i];
    user->lastSequence[i] = 0;
    channel.next = 0;
    channel.count = 0;
    for (uint32_t h = 0; h < kSequenceRecords; ++h) {
      channel.numbers[h] = 0;
    }
  }
  std::memset(&user->localTalker, 0, sizeof(user->localTalker));
  std::memset(&user->remoteTalker, 0, sizeof(user->remoteTalker));
  user->pingReceived = 0;
  return user;
}
DETIP_NATIVE(sub_8223D320, liveSessionUserAlloc);

// liveSessionUserRecount(): the users' counts rebuilt from the list: every active user, and the active remote users
// on a machine of their own (no counted machine shares an address with them in a session they are in). Only the first
// local user counts, and never as a machine.
void liveSessionUserRecount() {
  liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
  users->machineCount = 0;
  users->userCount = 0;
  for (uint32_t slot = 0; slot < kLocalUsers; ++slot) {
    users->machines[slot] = nullptr;
    users->users[slot] = nullptr;
  }
  ds::dsLinkedListNode_s* node = users->sentinel.nextPtr;
  if (node == nullptr) {
    return;
  }
  bool localCounted = false;
  for (; node != nullptr; node = node->nextPtr) {
    liveSessionUser_s* user = OwnerOf<liveSessionUser_s>(node);
    const uint32_t properties = user->properties;
    if ((properties & kUserInUse) == 0) {
      continue;
    }
    const bool local = (properties & kUserLocal) != 0;
    if (local) {
      const bool first = !localCounted;
      localCounted = true;
      if (!first) {
        continue;
      }
    } else if (static_cast<int32_t>(users->machineCount) > 0 && SharesMachine(user)) {
      continue;
    }
    if (!local) {
      users->machines[users->machineCount] = user;
      ++users->machineCount;
    }
    users->users[users->userCount] = user;
    ++users->userCount;
  }
}
DETIP_NATIVE(sub_8223D668, liveSessionUserRecount);

// liveSessionUserAdd(user, flags, sessionKey, xboxAddress, memberKey): the user joined the session of the key with
// that member key. This machine (flags 0x2) has its address cleared; a remote one keeps a copy of its XNADDR, its
// network address is set from it and it is marked as having one.
void liveSessionUserAdd(liveSessionUser_s* user, uint32_t flags, uint32_t sessionKey, const platform::online::XnAddr_s* xboxAddress, uint32_t memberKey) {
  const uint32_t key = sessionKey & 0xFF;
  user->memberKeys[key] = static_cast<int8_t>(memberKey);
  platform::online::XnAddr_s* stored = &user->xboxAddresses[key];
  if ((flags & kUserLocal) != 0) {
    user->addresses[key].addressSet = 0;
    std::memset(stored, 0, sizeof(*stored));
    return;
  }
  *stored = *xboxAddress;
  liveNetworkAddressSetAddressFromXboxAddress(&user->addresses[key], 2, 1000, stored, sessionKey);
  user->properties |= kUserHasXboxAddress;
}
DETIP_NATIVE(sub_8223D560, liveSessionUserAdd);

// liveSessionUserHeardFrom(user) (name proposed): the user is reachable again, with a retry time of 15 seconds when it
// is in the current session, else 45.
void liveSessionUserHeardFrom(liveSessionUser_s* user) {
  const uint32_t key = CurrentKey();
  float retry = kRetryOther;
  if (key < kSessionKeys && liveSessionUserIsInSession(user, key) != 0) {
    retry = kRetryInSession;
  }
  const uint32_t properties = user->properties;
  user->timerA = retry;
  user->properties = properties & ~kUserUnreachable;
}
DETIP_NATIVE(sub_8223CF50, liveSessionUserHeardFrom);

// liveSessionUserIsId(user, id) (name proposed): whether the user's id is the eight bytes at id.
uint32_t liveSessionUserIsId(const liveSessionUser_s* user, const uint64_t* id) {
  return user->id == *id ? 1u : 0u;
}
DETIP_NATIVE(sub_8223CFD8, liveSessionUserIsId);

// liveSessionUserHasAddress(user, sessionKey, address) (name proposed): whether the user has an address in the
// session and it is address. The set test uses the key as given, the address the current session's for 101; natively
// a key past the two sessions has no address.
uint32_t liveSessionUserHasAddress(const liveSessionUser_s* user, uint32_t sessionKey, const liveNetworkAddress_s* address) {
  const uint32_t given = sessionKey & 0xFF;
  if (given >= kSessionKeys || user->addresses[given].addressSet == 0) {
    return 0;
  }
  const uint32_t key = ResolveKey(sessionKey) & 0xFF;
  return static_cast<uint32_t>(liveNetworkAddressAreEqual(&user->addresses[key], address));
}
DETIP_NATIVE(sub_8223D060, liveSessionUserHasAddress);

// liveSessionUserIsInSession(user, sessionKey) (name proposed): the user's flag for the session (the current one for
// 101); natively a key past the two sessions has none.
uint32_t liveSessionUserIsInSession(const liveSessionUser_s* user, uint32_t sessionKey) {
  const uint32_t key = ResolveKey(sessionKey) & 0xFF;
  return key < kSessionKeys ? user->inSession[key] : 0;
}
DETIP_NATIVE(sub_8223D0E8, liveSessionUserIsInSession);

// liveSessionUserClear(): every user's packets in flight and ping statistics reset (the samples to 1).
void liveSessionUserClear() {
  for (ds::dsLinkedListNode_s* node = liveSessionUsersGetWorkspace()->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    liveSessionUser_s* user = OwnerOf<liveSessionUser_s>(node);
    liveSessionUserPacketRecord_s* record = user->packets;
    std::memset(record->bytes, 0, record->size);
    user->packetsWrapped = 0;
    user->packetsLast = 0;
    user->packetsInFlight = 0;
    user->pingTime = 0;
    for (liveSessionUserStats_s& stats : user->stats) {
      stats.mean = 1.0f;
      stats.index = 0;
      for (float& sample : stats.samples) {
        sample = 1.0f;
      }
    }
  }
}
DETIP_NATIVE(sub_8223D140, liveSessionUserClear);

// liveSessionUserAddSample(stats, sample) (name proposed): the sample stored in the ring of eight, and the mean kept
// without the highest and the lowest sample.
void liveSessionUserAddSample(liveSessionUserStats_s* stats, float sample) {
  stats->samples[stats->index] = sample;
  const uint32_t index = stats->index + 1;
  stats->index = index;
  if (index >= kUserSamples) {
    stats->index = 0;
  }
  float sum = 0.0f;
  float lowest = 1.0f;
  float highest = 0.0f;
  for (uint32_t i = 0; i < kUserSamples; ++i) {
    const float value = stats->samples[i];
    sum += value;
    lowest = std::min(value, lowest);
    highest = std::max(value, highest);
  }
  const float extremes = highest + lowest;
  stats->mean = (sum - extremes) * kOneSixth;
}
DETIP_NATIVE(sub_8223D230, liveSessionUserAddSample);

}  // namespace detip::native::live

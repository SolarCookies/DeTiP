// live_friends_list, native: a user's friends list (stage 1 game/live/live_friends/live_friends_list.cpp), enumerated
// from the online service and filtered by the list's properties.

#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kPrivilegeMultiplayerSessions = 254;  // XPRIVILEGE_MULTIPLAYER_SESSIONS
constexpr uint32_t kFriendsEnumerated = 100;
constexpr uint32_t kFriendRequestBits = 0xC0000000u;
constexpr uint32_t kErrorFunctionFailed = 0x8000065Bu;  // what the friends enumerator fails with, ERROR_FUNCTION_FAILED
constexpr uint32_t kErrorNoMoreFiles = 1627;            // ERROR_NO_MORE_FILES: the enumeration is over

liveUserInst_s& User(uint32_t userIndex) {
  return liveUserGroupGetWorkspace()->users[userIndex];
}

// meLiveFriendsListSetMode(list, Complete), inlined: an enumeration in progress closed, then the user added and the
// list pruned. Nothing when the list is complete already.
void Complete(liveFriendsListInst_s* list) {
  const uint32_t mode = list->mode;
  if (mode == kFriendsListModeComplete) {
    return;
  }
  if (mode == kFriendsListModeProcessing) {
    platform::HandleClose(list->handle);
  }
  list->mode = kFriendsListModeComplete;
  meLiveFriendsListAddYourself(list);
  meLiveFriendsListPrune(list);
}

}  // namespace

// liveFriendsListInit(listPtr, userIndex, properties): *listPtr becomes a new list from the process heap, set up.
void liveFriendsListInit(liveFriendsList_s** out, uint32_t user, uint32_t properties) {
  liveFriendsListInst_s* list = static_cast<liveFriendsListInst_s*>(liveMemAlloc(sizeof(liveFriendsListInst_s)));
  *out = list;
  liveFriendsListSetup(list, user, properties);
}
DETIP_NATIVE(sub_8222CE90, liveFriendsListInit);

// liveFriendsListRelease(list): the list completed (closing its enumeration) and freed.
void liveFriendsListRelease(liveFriendsList_s* list) {
  Complete(list);
  liveMemFree(list);
}
DETIP_NATIVE(sub_8222CEE8, liveFriendsListRelease);

// liveFriendsListSetup(list, userIndex, properties): starts the enumeration, or completes the list at once when the
// user may not see it: no multiplayer privilege, no right to communicate or to see user content, or no digital
// objects, each when the properties ask for the check. With NoList (retail) the list holds just the user.
void liveFriendsListSetup(liveFriendsList_s* list, uint32_t user, uint32_t properties) {
  list->userIndex = user;
  list->properties = properties;
  list->mode = kFriendsListModeNull;
  list->numOfFriends = 0;
  list->lastResult = 0;
  if (properties & kFriendsListNoList) {
    list->properties = properties | kFriendsListIncludeMyself;
    list->mode = kFriendsListModeComplete;
    meLiveFriendsListAddYourself(list);
    meLiveFriendsListPrune(list);
    return;
  }
  if (properties & kFriendsListCheckAbilityToPlayOnline) {
    int32_t allowed = 0;
    platform::online::UserCheckPrivilege(user, kPrivilegeMultiplayerSessions, &allowed);
    if (allowed == 0) {
      Complete(list);
      return;
    }
  }
  if ((list->properties & kFriendsListCheckAbilityToCommunicate) && liveUserPrivilegeCanCommunicate(user) == 1) {
    Complete(list);
    return;
  }
  if ((list->properties & kFriendsListCheckAbilityToViewUserCreateContent) && liveUserPrivilegeCanViewUserCreateContent(user) == 1) {
    Complete(list);
    return;
  }
  if ((list->properties & kFriendsListCheckDigitalObjects) && *app::appMainDigitalObjectsGetState() == 0) {
    Complete(list);
    return;
  }
  meLiveFriendsListSetMode(list, kFriendsListModeProcessing);
}
DETIP_NATIVE(sub_8222CF58, liveFriendsListSetup);

// liveFriendsListTick(list): follows the enumeration and completes the list when it is over. Returns whether the
// list is complete.
int32_t liveFriendsListTick(liveFriendsList_s* list) {
  if (list->mode == kFriendsListModeProcessing && list->overlapped.internalLow != kErrorIoPending) {
    const uint32_t result = platform::AsyncGetResult(&list->overlapped, &list->numOfFriends, 1);
    list->lastResult = result;
    if (result == 0 || result == kErrorNoMoreFiles) {
      Complete(list);
    }
  }
  return list->mode == kFriendsListModeComplete ? 1 : 0;
}
DETIP_NATIVE(sub_8222D148, liveFriendsListTick);

// meLiveFriendsListSetMode(list, mode): Processing creates the enumerator and starts enumerating, into the second
// slot when the user takes the first; a failure completes the list empty. Complete adds the user and prunes.
void meLiveFriendsListSetMode(liveFriendsList_s* list, uint32_t mode) {
  if (list->mode == mode) {
    return;
  }
  for (;;) {
    if (list->mode == kFriendsListModeProcessing) {
      platform::HandleClose(list->handle);
    }
    list->mode = mode;
    if (mode != kFriendsListModeProcessing) {
      if (mode == kFriendsListModeComplete) {
        meLiveFriendsListAddYourself(list);
        meLiveFriendsListPrune(list);
      }
      return;
    }
    const uint32_t first = list->properties & kFriendsListIncludeMyself;
    const uint32_t result = platform::online::FriendsCreateEnumerator(list->userIndex, 0, kFriendsEnumerated, &list->friendsSize, &list->handle);
    list->lastResult = result;
    if (result == 0) {
      std::memset(&list->overlapped, 0, sizeof(list->overlapped));
      list->lastResult = platform::online::Enumerate(list->handle, &list->friends[first], list->friendsSize, nullptr, &list->overlapped);
      return;
    }
    if (result == kErrorFunctionFailed) {
      // The original asks for the extended error of no overlapped.
      list->lastResult = platform::AsyncGetExtendedError(nullptr);
    }
    list->numOfFriends = 0;
    mode = kFriendsListModeComplete;
    list->friendsSize = 0;
    if (list->mode == kFriendsListModeComplete) {
      return;
    }
  }
}
DETIP_NATIVE(sub_8222D1F0, meLiveFriendsListSetMode);

// meLiveFriendsListAddYourself(list): with IncludeMyself, the user's own id and gamertag in the first slot (cleared
// when the user group has nobody there), and counted.
void meLiveFriendsListAddYourself(liveFriendsList_s* list) {
  if (!(list->properties & kFriendsListIncludeMyself)) {
    return;
  }
  liveFriend_s* self = &list->friends[0];
  std::memset(self, 0, sizeof(liveFriend_s));
  const liveUserInst_s& user = User(list->userIndex);
  if (user.set != 0) {
    self->xuid = user.userId;
    gl::glStringUnicodeConvertUnicode2Ansi(self->gamertag, user.tag, 16);
  } else {
    self->xuid = 0;
    self->gamertag[0] = 0;
  }
  ++list->numOfFriends;
}
DETIP_NATIVE(sub_8222D308, meLiveFriendsListAddYourself);

// meLiveFriendsListPrune(list): with OnlyKeepAcceptedFriends, every friend whose request is still pending removed, the
// rest of the 100 slots moved down over it.
void meLiveFriendsListPrune(liveFriendsList_s* list) {
  if (!(list->properties & kFriendsListOnlyKeepAcceptedFriends) || list->numOfFriends == 0) {
    return;
  }
  uint32_t index = 0;
  uint32_t nextIndex = 1;
  do {
    liveFriend_s* slot = &list->friends[index];
    const liveFriend_s* source = nextIndex < list->numOfFriends ? &list->friends[nextIndex] : nullptr;
    if (slot->friendState & kFriendRequestBits) {
      std::memset(slot, 0, sizeof(liveFriend_s));
      if (source != nullptr) {
        std::memmove(slot, source, (kFriendsEnumerated - index) * sizeof(liveFriend_s));
      }
      --list->numOfFriends;
      --index;
      --nextIndex;
    }
    ++index;
    ++nextIndex;
  } while (index < list->numOfFriends);
}
DETIP_NATIVE(sub_8222D3E0, meLiveFriendsListPrune);

// liveFriendsListAreUsersFriends(userIndex, xuid) (name proposed): whether xuid is a friend of the user, who must be
// signed in to Live. 0 when the question fails.
int32_t liveFriendsListAreUsersFriends(uint32_t user, uint64_t xuid) {
  const liveUserInst_s& slot = User(user);
  if (slot.set == 0 || slot.state != kUserStateActiveLive) {
    return 0;
  }
  int32_t friends = 0;
  const uint64_t id = xuid;
  if (platform::online::UserAreUsersFriends(user, &id, 1, &friends, nullptr) != 0) {
    return 0;
  }
  return friends;
}
DETIP_NATIVE(sub_8222D4B0, liveFriendsListAreUsersFriends);

// liveFriendsListGetCount(list) (native only): the friends the list holds (+4, numOfFriends), the user among them with
// IncludeMyself. The original's users read the word inline.
uint32_t liveFriendsListGetCount(const liveFriendsList_s* list) {
  return list->numOfFriends;
}

// Native only, what the competition lobby and the journal's leaderboard do inline in the original: a list taken from
// the process heap (as liveFriendsListInit takes it; liveFriendsListRelease frees it) for liveFriendsListSetup, its
// mode (+8, kFriendsListModeComplete once ready), and a friend's xuid and ANSI gamertag.
liveFriendsList_s* liveFriendsListAllocate() {
  return static_cast<liveFriendsListInst_s*>(liveMemAlloc(sizeof(liveFriendsListInst_s)));
}

int32_t liveFriendsListGetState(const liveFriendsList_s* list) {
  return static_cast<int32_t>(list->mode);
}

uint64_t liveFriendsListGetXuid(const liveFriendsList_s* list, uint32_t index) {
  return list->friends[index].xuid;
}

const char* liveFriendsListGetName(const liveFriendsList_s* list, uint32_t index) {
  return list->friends[index].gamertag;
}

// liveHresultConvertToLocal(result): a Winsock error, as itself or as its HRESULT, or an XNet error turned into the
// game's own live error; anything else becomes the generic one.
uint32_t liveHresultConvertToLocal(uint32_t hr) {
  switch (hr) {
    case 10013:
    case 0x8007271Du:
      return 0x8014030Fu;
    case 10022:
    case 0x80072726u:
      return 0x80140301u;
    case 10035:
    case 0x80072733u:
      return 0x8014030Eu;
    case 10036:
    case 0x80072734u:
      return 0x80140305u;
    case 10038:
    case 0x80072736u:
      return 0x80140308u;
    case 10040:
    case 0x80072738u:
      return 0x80140311u;
    case 10047:
    case 0x8007273Fu:
      return 0x8014030Au;
    case 10048:
    case 0x80072740u:
      return 0x8014030Du;
    case 10049:
    case 0x80072741u:
      return 0x80140302u;
    case 10054:
    case 0x80072746u:
      return 0x80140303u;
    case 10055:
    case 0x80072747u:
      return 0x80140307u;
    case 10056:
    case 0x80072748u:
      return 0x80140306u;
    case 10057:
    case 0x80072749u:
      return 0x8014030Cu;
    case 10058:
    case 0x8007274Au:
      return 0x80140310u;
    case 10060:
    case 0x8007274Cu:
      return 0x8014030Bu;
    case 10065:
    case 0x80072751u:
      return 0x80140309u;
    case 10093:
    case 0x8007276Du:
      return 0x80140304u;
    case 0x80150002u:
      return 0x80140204u;
    case 0x80150003u:
      return 0x80140206u;
    case 0x80150005u:
      return 0x80140207u;
    case 0x80150006u:
      return 0x80140205u;
    case 0x80150008u:
      return 0x80140202u;
    case 0x80150009u:
      return 0x80140203u;
    default:
      return 0x80149901u;
  }
}
DETIP_NATIVE(sub_8222D548, liveHresultConvertToLocal);

}  // namespace detip::native::live

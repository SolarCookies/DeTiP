// live_user_group, native: the local users (stage 1 game/live/live_user/live_user_group.cpp): who is signed in on which
// controller, their gamertags and ids, the default user, and each user's key in the two session instances.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kNotifySignOnMask = 10;
constexpr float kAssessDelay = 2.0f;                              // 820E6F80
constexpr float kAssessNow = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 8204A4A0
constexpr uint32_t kTagChars = 16;

constexpr uint32_t kMsgLiveUsersChanged = 246;
constexpr uint32_t kReasonHostSignedOut = 0x80140614u;
constexpr uint32_t kReasonUserSignedOut = 0x80140615u;

// The users changed message (246): the users that signed out or changed and those signed in, then the old keys of
// each user in each session instance.
struct liveUsersChangedMsg_s {
  obj::objMsg_s header;
  uint32_t changed;
  uint32_t added;
  uint32_t unknown_0C;
  int8_t oldKeys[kSessionKeys][kLocalUsers];
};

liveUserInst_s& User(uint32_t userIndex) {
  return liveUserGroupGetWorkspace()->users[userIndex];
}

// liveUserInstClear, inlined: the slot empty, no controller, no keys.
void ClearUser(liveUserInst_s& user) {
  user.set = 0;
  user.guest = 0;
  user.member = nullptr;
  user.state = kUserStateInactive;
  user.userIndex = -1;
  user.sessionKey[0] = -1;
  user.sessionKey[1] = -1;
  user.userId = 0;
  user.tag[0] = 0;
}

// liveUserInstUpdateState, inlined: the state from the sign in state; 3 and up leave it.
void UpdateState(liveUserInst_s& user) {
  const uint32_t signin = platform::online::UserGetSigninState(static_cast<uint32_t>(user.userIndex));
  if (signin < 3) {
    user.state = static_cast<int32_t>(signin);
  }
}

// A user's key in a session instance, by the key's index; past the two keys the original reads the bytes after them
// in the user's slot, which natively stays inside it.
int8_t& UserKey(uint32_t userIndex, uint32_t key) {
  return reinterpret_cast<int8_t*>(User(userIndex).sessionKey)[key];
}

// The user just added becomes the default user when there is none, while it is set.
void ElectDefaultUser(meLiveUserGroup_s* group, uint32_t userIndex) {
  const int32_t defaultUser = group->defaultUser;
  ++group->numUsers;
  if (defaultUser == -1) {
    group->defaultUser = User(userIndex).set != 0 ? static_cast<int32_t>(userIndex) : -1;
  }
}

// The profile's gamertag read and widened into tag.
void ReadName(uint32_t userIndex, char16_t* tag) {
  char name[kTagChars] = {};
  platform::online::UserGetName(userIndex, name, kTagChars);
  gl::glStringUnicodeConvertAnsi2Unicode(tag, name, kTagChars);
}

// wcsncmp(a, b, count) (the guest CRT's): the first difference of up to count characters, stopping at a terminator.
int32_t CompareTags(const char16_t* a, const char16_t* b, uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) {
    if (a[i] != b[i]) {
      return a[i] < b[i] ? -1 : 1;
    }
    if (a[i] == 0) {
      return 0;
    }
  }
  return 0;
}

// The notify's callback, as the notify module calls it.
void NewUserCallback(const game::gameNotifyData_s* data) {
  meLiveUserNewUserCallback(data);
}

}  // namespace

// liveUserGroupInit(params): every user slot cleared, the group emptied, and a sign on notify that assesses the users
// two seconds later. Returns 0.
int32_t liveUserGroupInit(const liveMainParams_s* params) {
  meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  group->timer = 0.0f;
  group->defaultUser = -1;
  group->numUsers = 0;
  group->firstTickBodge = 0;
  for (uint32_t i = 0; i < kLocalUsers; ++i) {
    group->users[i].tag[0] = 0;
    ClearUser(group->users[i]);
    group->set[i] = 0;
  }
  meLiveUserGroupClear();
  game::gameNotifyCallbackInit(reinterpret_cast<Ptr<game::gameNotifyNode_s>*>(&group->notifySignOn), 0, kNotifySignOnMask, NewUserCallback, nullptr);
  return 0;
}
DETIP_NATIVE(sub_8223E6C8, liveUserGroupInit);

// liveUserGroupRelease(): the group emptied and every slot cleared. Returns 0.
int32_t liveUserGroupRelease() {
  meLiveUserGroupClear();
  meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  for (uint32_t i = 0; i < kLocalUsers; ++i) {
    ClearUser(group->users[i]);
  }
  return 0;
}
DETIP_NATIVE(sub_8223E788, liveUserGroupRelease);

// liveUserGroupTick(): the users assessed on the first tick, and again when the timer a sign on started runs out.
// Returns 0.
int32_t liveUserGroupTick() {
  meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  if (group->firstTickBodge == 0) {
    meLiveUserAssessUsers();
    group->firstTickBodge = 1;
  }
  const float timer = group->timer;
  if (!(timer > 0.0f)) {
    return 0;
  }
  const float left = timer - app::appGetDeltaTick();
  group->timer = left;
  if (!(left > 0.0f)) {
    group->timer = 0.0f;
  } else if (!(left < kAssessNow)) {
    return 0;
  }
  meLiveUserAssessUsers();
  group->timer = 0.0f;
  return 0;
}
DETIP_NATIVE(sub_8223E7F8, liveUserGroupTick);

// meLiveUserGroupAddUser(userIndex, tag): the controller's user in its slot. With a tag it is a guest of that name and
// no id; without one the signed in profile's id, gamertag and state. The first user added becomes the default user.
void meLiveUserGroupAddUser(uint32_t user, const char16_t* name) {
  meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  liveUserInst_s& slot = User(user);
  slot.set = 1;
  slot.userIndex = static_cast<int32_t>(user);
  if (name != nullptr) {
    slot.guest = 1;
    slot.userId = 0;
    libcmt::wcsncpy_s(slot.tag, kTagChars, name, kTagChars);
    slot.state = kUserStateInactive;
  } else {
    slot.guest = 0;
    platform::online::UserGetXuid(user, &slot.userId);
    ReadName(user, slot.tag);
    liveUserInstUpdateState(&slot);
  }
  group->set[user] = 1;
  ElectDefaultUser(group, user);
}
DETIP_NATIVE(sub_8223E898, meLiveUserGroupAddUser);

// meLiveUserGroupRemoveUser(userIndex): the slot cleared. The default user goes when the group is empty or the
// default user's slot is. Retail reads the slot of the default user -1 when there is none; natively that is no slot.
void meLiveUserGroupRemoveUser(uint32_t user) {
  meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  meClearUser(&User(user));
  group->set[user] = 0;
  const int32_t numUsers = group->numUsers - 1;
  group->numUsers = numUsers;
  if (numUsers == 0 || group->defaultUser < 0 || User(static_cast<uint32_t>(group->defaultUser)).set == 0) {
    group->defaultUser = -1;
  }
}
DETIP_NATIVE(sub_8223E998, meLiveUserGroupRemoveUser);

// liveUserGroupGetSessionKey(userIndex, sessionKey): the user's key in the session instance of sessionKey (101 for
// the current one), -1 when that is no instance. The key sign extended, as the original's callers test it.
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey) {
  const uint32_t key = ResolveKey(sessionKey) & 0xFF;
  if (key == kSessionKeyNone) {
    return 0xFFFFFFFFu;
  }
  return static_cast<uint32_t>(static_cast<int32_t>(UserKey(user, key)));
}
DETIP_NATIVE(sub_8223EA30, liveUserGroupGetSessionKey);

// liveUserGroupGetDefaultUsersSessionKey(sessionKey): the default user's key in that session instance, -1 without a
// default user.
uint32_t liveUserGroupGetDefaultUsersSessionKey(uint32_t sessionKey) {
  const int32_t defaultUser = liveUserGroupGetWorkspace()->defaultUser;
  if (defaultUser == -1) {
    return 0xFFFFFFFFu;
  }
  return liveUserGroupGetSessionKey(static_cast<uint32_t>(defaultUser), sessionKey);
}
DETIP_NATIVE(sub_8223EAA0, liveUserGroupGetDefaultUsersSessionKey);

// liveUserGroupIsDefaultUserInSession(sessionKey) (name proposed; IDA has liveUserGroupGetDefaultUsersSessionKey):
// whether the default user has a key in that session instance.
int32_t liveUserGroupIsDefaultUserInSession(uint32_t sessionKey) {
  const int32_t defaultUser = liveUserGroupGetWorkspace()->defaultUser;
  const int8_t key = defaultUser == -1 ? static_cast<int8_t>(-1) : static_cast<int8_t>(liveUserGroupGetSessionKey(static_cast<uint32_t>(defaultUser), sessionKey));
  return key > -1 ? 1 : 0;
}
DETIP_NATIVE(sub_8223EAC8, liveUserGroupIsDefaultUserInSession);

// liveUserGroupGetDefaultUsersState(): the default user's liveUserState_e, Inactive without one.
int32_t liveUserGroupGetDefaultUsersState() {
  const int32_t defaultUser = liveUserGroupGetWorkspace()->defaultUser;
  if (defaultUser == -1) {
    return kUserStateInactive;
  }
  return User(static_cast<uint32_t>(defaultUser)).state;
}
DETIP_NATIVE(sub_8223EB20, liveUserGroupGetDefaultUsersState);

// liveUserGroupIsDefaultUserSignedInLive(): whether the default user is signed in to Live.
int32_t liveUserGroupIsDefaultUserSignedInLive() {
  const int32_t defaultUser = liveUserGroupGetWorkspace()->defaultUser;
  const int32_t state = defaultUser == -1 ? 0 : User(static_cast<uint32_t>(defaultUser)).state;
  return state == kUserStateActiveLive ? 1 : 0;
}
DETIP_NATIVE(sub_8223EB58, liveUserGroupIsDefaultUserSignedInLive);

// liveUserGroupGetSignedInMask(): a bit per controller whose slot holds a signed in profile (not a guest). The
// argument is not read.
uint32_t liveUserGroupGetSignedInMask(uint32_t group) {
  uint32_t mask = 0;
  for (uint32_t i = 0; i < kLocalUsers; ++i) {
    const liveUserInst_s& user = User(i);
    if (user.set != 0 && user.guest == 0) {
      mask |= 1u << i;
    }
  }
  return mask;
}
DETIP_NATIVE(sub_8223EBA8, liveUserGroupGetSignedInMask);

// meLiveUserGroupClear(): every user removed, no default user.
void meLiveUserGroupClear() {
  meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  for (uint32_t i = 0; i < kLocalUsers; ++i) {
    if (group->set[i] != 0) {
      meLiveUserGroupRemoveUser(i);
    }
  }
  group->numUsers = 0;
  group->defaultUser = -1;
}
DETIP_NATIVE(sub_8223EC28, meLiveUserGroupClear);

// meLiveUserNewUserCallback(notification): a sign on change; the users are assessed two seconds later.
void meLiveUserNewUserCallback(const game::gameNotifyData_s* data) {
  liveUserGroupGetWorkspace()->timer = kAssessDelay;
}
DETIP_NATIVE(sub_8223EC88, meLiveUserNewUserCallback);

// meLiveUserAssessUsers(): every controller whose sign in changed (signed in or out, or another profile) has its user
// taken out of both session instances (the whole group when it hosts) and removed, then added again from the profile
// signed in now. The states are brought up to date and the scenes told who left and who came.
void meLiveUserAssessUsers() {
  liveUsersChangedMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgLiveUsersChanged);
  const uint32_t signedIn = liveUserGroupGetSignedInMask(0);
  meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  msg.added = 0;
  msg.changed = 0;
  msg.unknown_0C = 0;
  for (uint32_t i = 0; i < kLocalUsers; ++i) {
    const uint32_t bit = 1u << i;
    const uint32_t was = (bit & signedIn) != 0 ? 1u : 0u;
    const uint32_t now = platform::online::UserGetSigninState(i) != 0 ? 1u : 0u;
    bool differs = now != was;
    if (!differs && was != 0 && now != 0) {
      char16_t tag[kTagChars] = {};
      ReadName(i, tag);
      differs = CompareTags(User(i).tag, tag, kTagChars) != 0;
    }
    if (differs) {
      msg.changed |= bit;
    }
  }
  if (msg.changed != 0) {
    for (uint32_t i = 0; i < kLocalUsers; ++i) {
      const uint32_t bit = 1u << i;
      for (uint32_t k = 0; k < kSessionKeys; ++k) {
        msg.oldKeys[k][i] = -1;
      }
      if ((bit & msg.changed) == 0) {
        continue;
      }
      if (group->set[i] != 0) {
        for (uint32_t k = 0; k < kSessionKeys; ++k) {
          liveSessionInst_s* inst = SessionInst(k);
          if (inst == nullptr) {
            continue;
          }
          const int32_t state = inst->mode;
          if (state != kInstStateActive && state != kInstStateActivating) {
            continue;
          }
          const uint32_t key = ResolveKey(k) & 0xFF;
          const uint32_t userKey = key == kSessionKeyNone ? 0xFFFFFFFFu : static_cast<uint32_t>(static_cast<uint8_t>(UserKey(i, key)));
          msg.oldKeys[k][i] = static_cast<int8_t>(userKey);
          if (static_cast<int8_t>(userKey) <= -1) {
            continue;
          }
          liveSessionInst_s* owner = SessionInst(k);
          if (owner->hostKey == static_cast<int8_t>(userKey)) {
            liveSessionGroupRemoveAll(GroupOf(SessionInst(k)), kReasonHostSignedOut);
          } else {
            liveSessionGroupRemoveByKeyOrAddress(GroupOf(SessionInst(k)), userKey, nullptr, kReasonUserSignedOut);
          }
        }
        meLiveUserGroupRemoveUser(i);
      }
      if (platform::online::UserGetSigninState(i) == 0) {
        continue;
      }
      msg.added |= bit;
      liveUserInst_s& user = User(i);
      user.guest = 0;
      user.userIndex = static_cast<int32_t>(i);
      user.set = 1;
      platform::online::UserGetXuid(i, &user.userId);
      ReadName(i, user.tag);
      UpdateState(user);
      group->set[i] = 1;
      ElectDefaultUser(group, i);
    }
  }
  for (uint32_t i = 0; i < kLocalUsers; ++i) {
    UpdateState(User(i));
  }
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
}
DETIP_NATIVE(sub_8223ECA0, meLiveUserAssessUsers);

// Fields other modules read inline (native only): whether a user's slot holds one, the default user's slot (-1 for none)
// and a user's XUID.
int32_t liveUserGroupIsUserSet(uint32_t user) {
  return liveUserGroupGetWorkspace()->users[user].set;
}

int32_t liveGetLocalUserGroup() {
  return liveUserGroupGetWorkspace()->defaultUser;
}

uint64_t liveUserGroupGetUserId(uint32_t user) {
  return liveUserGroupGetWorkspace()->users[user].userId;
}

}  // namespace detip::native::live

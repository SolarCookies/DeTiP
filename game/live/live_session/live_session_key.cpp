// live_session_key, native: the users of a session group by their key (stage 1
// game/live/live_session/live_session_key.cpp): whether a key holds a user, and the user's flags, id and tag.

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

// The session user of a key in the session of sessionKey, null for none. Retail reads the slot of a missing instance
// at address 0; natively there is no user.
liveSessionUser_s* GroupUser(uint32_t sessionKey, uint32_t userKey) {
  return GroupMember(GroupOf(SessionInst(sessionKey)), userKey);
}

}  // namespace

// liveSessionGroupUserIsActive(sessionKey, userKey): whether the key holds a user that is set.
uint32_t liveSessionGroupUserIsActive(uint32_t sessionKey, uint32_t userKey) {
  const liveSessionUser_s* user = GroupUser(sessionKey, userKey);
  if (user == nullptr || static_cast<int8_t>(userKey) <= -1) {
    return 0;
  }
  return user->properties & kUserInUse;
}
DETIP_NATIVE(sub_8223A138, liveSessionGroupUserIsActive);

// liveSessionGroupGetUser(sessionKey, userKey) (name proposed): the key's session user, null for none.
liveSessionUser_s* liveSessionGroupGetUser(uint32_t sessionKey, uint32_t userKey) {
  return GroupUser(sessionKey, userKey);
}
DETIP_NATIVE(sub_8223A1B0, liveSessionGroupGetUser);

// liveSessionGroupUserIsSet(sessionKey, userKey) (name proposed): as liveSessionGroupUserIsActive, without the test of
// the key itself.
int32_t liveSessionGroupUserIsSet(uint32_t sessionKey, uint32_t userKey) {
  const liveSessionUser_s* user = GroupUser(sessionKey, userKey);
  if (user == nullptr) {
    return 0;
  }
  return static_cast<int32_t>(user->properties & kUserInUse);
}
DETIP_NATIVE(sub_8223A208, liveSessionGroupUserIsSet);

// liveSessionGroupUserIsLocal(sessionKey, userKey) (name proposed): the key's user's Local flag (2); the user must
// exist.
uint32_t liveSessionGroupUserIsLocal(uint32_t sessionKey, uint32_t userKey) {
  return GroupUser(sessionKey, userKey)->properties & kUserLocal;
}
DETIP_NATIVE(sub_8223A278, liveSessionGroupUserIsLocal);

// liveSessionGroupUserGetId(sessionKey, userKey) (name proposed): the key's user's XUID; the user must exist.
uint64_t liveSessionGroupUserGetId(uint32_t sessionKey, uint32_t userKey) {
  return GroupUser(sessionKey, userKey)->id;
}
DETIP_NATIVE(sub_8223A2D8, liveSessionGroupUserGetId);

// liveSessionGroupUserGetTag(sessionKey, userKey) (name proposed): the key's user's gamertag; the user must exist.
const char16_t* liveSessionGroupUserGetTag(uint32_t sessionKey, uint32_t userKey) {
  return GroupUser(sessionKey, userKey)->name;
}
DETIP_NATIVE(sub_8223A330, liveSessionGroupUserGetTag);

// liveSessionGroupAreAllUsersAddedByAll(sessionKey) (name proposed): whether every set user of the four keys has been
// added by all the machines.
int32_t liveSessionGroupAreAllUsersAddedByAll(uint32_t sessionKey) {
  liveSessionGroup_s* group = GroupOf(SessionInst(sessionKey));
  if (group == nullptr) {
    return 1;
  }
  for (uint32_t key = 0; key < kGroupSlots; ++key) {
    const liveSessionGroupSlot_s& slot = group->slots[key];
    const liveSessionUser_s* user = slot.member;
    if (user != nullptr && (user->properties & kUserInUse) && slot.addedByAll == 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8223A388, liveSessionGroupAreAllUsersAddedByAll);

}  // namespace detip::native::live

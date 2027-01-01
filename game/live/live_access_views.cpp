// live_access_views, native: more of live_access.cpp's accessors, for the modules that name a session and its users after
// their own types.

#include <cstdint>

#include "game/live/live.h"

namespace detip::native::live {

struct liveSession_s;       // a session
struct liveUser_s;          // a session user

// The running show's session, of key 1.
liveSession_s* liveSessionsGetShow() {
  return reinterpret_cast<liveSession_s*>(liveSessionGetWorkspace()->instances[1].get());
}

// A user's session user (+64 of its 72 bytes), null without one, and that one's XUID.
const uint64_t* liveUserGroupGetMemberXuid(uint32_t user) {
  const liveSessionUser_s* const member = liveUserGroupGetWorkspace()->users[user].member;
  return member != nullptr ? &member->id : nullptr;
}

liveUser_s* liveUserGroupGetUser(uint32_t user) {
  return reinterpret_cast<liveUser_s*>(liveUserGroupGetWorkspace()->users[user].member.get());
}

uint64_t liveUserGetXuid(const liveUser_s* user) {
  return reinterpret_cast<const liveSessionUser_s*>(user)->id;
}

}  // namespace detip::native::live

// live_user_inst, native: one local user of the user group (stage 1 game/live/live_user/live_user_inst.cpp).

#include "core/native.h"
#include "game/live/live.h"

namespace detip::native::live {

// liveUserInstUpdateState(user): the user's state from the controller's sign in state (not signed in, signed in
// locally, signed in to Live); anything else leaves it. Returns the state.
int32_t liveUserInstUpdateState(liveUserInst_s* user) {
  const uint32_t signin = platform::online::UserGetSigninState(static_cast<uint32_t>(user->userIndex));
  if (signin < 3) {
    user->state = static_cast<int32_t>(signin);
  }
  return user->state;
}
DETIP_NATIVE(sub_8223F0C8, liveUserInstUpdateState);

// meClearUser(user): the slot empty, no controller, no keys.
void meClearUser(liveUserInst_s* user) {
  user->userIndex = -1;
  user->set = 0;
  user->guest = 0;
  user->member = nullptr;
  user->state = kUserStateInactive;
  user->sessionKey[0] = -1;
  user->sessionKey[1] = -1;
  user->userId = 0;
  user->tag[0] = 0;
}
DETIP_NATIVE(sub_8223F128, meClearUser);

}  // namespace detip::native::live

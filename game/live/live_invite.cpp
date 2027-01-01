// live_invite, native: game invites sent to a friend through the online service, one unit per invite (stage 1
// game/live/live_invite.cpp).

#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live.h"
#include "game/live/live_pending.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kInviteModeMax = 3;

}  // namespace

// meLiveInviteUnitTick(unit): None sends the invite, SendInvite waits for it, SentInvite frees the message. Returns
// 1 once the invite is done with, else 0.
uint32_t meLiveInviteUnitTick(liveInviteUnit_s* unit) {
  const uint32_t mode = unit->mode;
  if (mode < kInviteModeSendInvite) {
    unit->mode = kInviteModeSendInvite;
    meSetInviteMode(unit);
    return 0;
  }
  if (mode == kInviteModeSendInvite) {
    if (unit->overlapped.internalLow != kErrorIoPending) {
      unit->mode = kInviteModeSentInvite;
    }
    return 0;
  }
  if (mode >= kInviteModeMax) {
    return 0;
  }
  if (unit->message) {
    gl::glMemFree(unit->message);
  }
  unit->message = nullptr;
  return 1;
}
DETIP_NATIVE(sub_8222D968, meLiveInviteUnitTick);

// meSetInviteMode(unit): the invite sent from the signed in user to unit's friend, with unit's message.
void meSetInviteMode(liveInviteUnit_s* unit) {
  std::memset(&unit->overlapped, 0, sizeof(unit->overlapped));
  platform::online::InviteSend(ui::uiSystemInstGetUserIndex(), 1, &unit->xuid, unit->message, &unit->overlapped);
}
DETIP_NATIVE(sub_8222DA08, meSetInviteMode);

}  // namespace detip::native::live

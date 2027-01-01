// pad_info_readall, native: the read all kind of pad info, which reads every port together. The player kind shares its
// player accessors.

#include "core/native.h"
#include "game/pad/pad.h"

namespace detip::native::pad {

namespace {

// The first port whose current page has any of buttons in `field`, else -1.
int32_t WhoHas(uint32_t padHistoryPage_s::*field, uint32_t buttons) {
  for (uint32_t port = 0; port < kHardwarePads; ++port) {
    if ((CurrentPage(&padHardwareGetWorkspace()->pads[port]->history)->*field & buttons) != 0) {
      return static_cast<int32_t>(port);
    }
  }
  return -1;
}

}  // namespace

// padInfoReadAllUpdate(info): every connected port's page, unless the info blocks them.
void padInfoReadAllUpdate(padInfo_s* info) {
  padHistoryUpdateWithReadAll(&info->history, info->block);
}
DETIP_NATIVE(sub_82253F90, padInfoReadAllUpdate);

// padInfoReadAllGetPlayer(info): the info's port (the player kind's getPlayer too).
uint32_t padInfoReadAllGetPlayer(const padInfo_s* info) {
  return info->player;
}
DETIP_NATIVE(sub_82253FA0, padInfoReadAllGetPlayer);

// padInfoPlayerSetPlayer(info, player): the info's port (the read all kind's setPlayer too).
void padInfoPlayerSetPlayer(padInfo_s* info, uint32_t player) {
  info->player = player;
}
DETIP_NATIVE(sub_82253FA8, padInfoPlayerSetPlayer);

// padInfoReadAllSetBlock(info, block)
void padInfoReadAllSetBlock(padInfo_s* info, uint32_t block) {
  info->block = block;
}
DETIP_NATIVE(sub_82253FB0, padInfoReadAllSetBlock);

// padInfoReadAllIsControllerPresent(info): without a player the status of every port, else the status bit of the
// player's port.
uint32_t padInfoReadAllIsControllerPresent(const padInfo_s* info) {
  const uint32_t player = info->player;
  if (player == 0xFFFFFFFF) {
    return padHardwareGetWorkspace()->status;
  }
  return padGetFlag(player) & padHardwareGetWorkspace()->status;
}
DETIP_NATIVE(sub_82253FB8, padInfoReadAllIsControllerPresent);

// padInfoReadAllWhoReleasedButton(info, buttons): the first port that released any of buttons, else -1.
int32_t padInfoReadAllWhoReleasedButton([[maybe_unused]] padInfo_s* info, uint32_t buttons) {
  return WhoHas(&padHistoryPage_s::released, buttons);
}
DETIP_NATIVE(sub_82253FF0, padInfoReadAllWhoReleasedButton);

// padInfoReadAllWhoPressedButton(info, buttons): the first port that pressed any of buttons, else -1.
int32_t padInfoReadAllWhoPressedButton([[maybe_unused]] padInfo_s* info, uint32_t buttons) {
  return WhoHas(&padHistoryPage_s::pressed, buttons);
}
DETIP_NATIVE(sub_82254048, padInfoReadAllWhoPressedButton);

// padInfoReadAllWhoHeldButton(info, buttons): the first port holding any of buttons, else -1.
int32_t padInfoReadAllWhoHeldButton([[maybe_unused]] padInfo_s* info, uint32_t buttons) {
  return WhoHas(&padHistoryPage_s::held, buttons);
}
DETIP_NATIVE(sub_822540A0, padInfoReadAllWhoHeldButton);

// padInfoReadAllWhoHasThisButtonActive(info, buttons): the first port with any of buttons down, else -1.
int32_t padInfoReadAllWhoHasThisButtonActive([[maybe_unused]] padInfo_s* info, uint32_t buttons) {
  return WhoHas(&padHistoryPage_s::buttons, buttons);
}
DETIP_NATIVE(sub_822540F8, padInfoReadAllWhoHasThisButtonActive);

}  // namespace detip::native::pad

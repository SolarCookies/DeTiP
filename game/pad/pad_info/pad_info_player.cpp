// pad_info_player, native: the player kind of pad info, which reads one port.

#include "core/native.h"
#include "game/pad/pad.h"

namespace detip::native::pad {

namespace {

// The info's port when its current page has any of buttons in `field`, else -1.
int32_t WhoHas(padInfo_s* info, uint32_t padHistoryPage_s::*field, uint32_t buttons) {
  if ((CurrentPage(&info->history)->*field & buttons) == 0) {
    return -1;
  }
  return static_cast<int32_t>(info->player);
}

}  // namespace

// padInfoGenericWhoHeldButton(info, buttons): nobody, -1. The generic and net sync kinds' Who functions.
int32_t padInfoGenericWhoHeldButton([[maybe_unused]] padInfo_s* info, [[maybe_unused]] uint32_t buttons) {
  return -1;
}
DETIP_NATIVE(sub_82253DD0, padInfoGenericWhoHeldButton);

// padInfoPlayerUpdate(info): the current page of the player's port, then the pending main stick if one was set.
void padInfoPlayerUpdate(padInfo_s* info) {
  padHardwareState_s* hardware = padHardwareGetWorkspace()->pads[info->player];
  padHistoryUpdateWithPage(&info->history, CurrentPage(&hardware->history));
  if (info->pendingStickSet == 0) {
    return;
  }
  padHistoryPage_s* page = CurrentPage(&info->history);
  page->sticks[0] = info->pendingStick;
  info->pendingStickSet = 0;
}
DETIP_NATIVE(sub_82253DD8, padInfoPlayerUpdate);

// padInfoPlayerIsControllerPresent(info): the status bit of the player's port, nonzero when connected.
uint32_t padInfoPlayerIsControllerPresent(const padInfo_s* info) {
  return padGetFlag(info->player) & padHardwareGetWorkspace()->status;
}
DETIP_NATIVE(sub_82253E88, padInfoPlayerIsControllerPresent);

// padInfoPlayerWhoReleasedButton(info, buttons): the player's port if any of buttons was released, else -1.
int32_t padInfoPlayerWhoReleasedButton(padInfo_s* info, uint32_t buttons) {
  return WhoHas(info, &padHistoryPage_s::released, buttons);
}
DETIP_NATIVE(sub_82253EB0, padInfoPlayerWhoReleasedButton);

// padInfoPlayerWhoPressedButton(info, buttons): the player's port if any of buttons was pressed, else -1.
int32_t padInfoPlayerWhoPressedButton(padInfo_s* info, uint32_t buttons) {
  return WhoHas(info, &padHistoryPage_s::pressed, buttons);
}
DETIP_NATIVE(sub_82253EE8, padInfoPlayerWhoPressedButton);

// padInfoPlayerWhoHeldButton(info, buttons): the player's port if any of buttons is held, else -1.
int32_t padInfoPlayerWhoHeldButton(padInfo_s* info, uint32_t buttons) {
  return WhoHas(info, &padHistoryPage_s::held, buttons);
}
DETIP_NATIVE(sub_82253F20, padInfoPlayerWhoHeldButton);

// padInfoPlayerWhoHasThisButtonActive(info, buttons): the player's port if any of buttons is down, else -1.
int32_t padInfoPlayerWhoHasThisButtonActive(padInfo_s* info, uint32_t buttons) {
  return WhoHas(info, &padHistoryPage_s::buttons, buttons);
}
DETIP_NATIVE(sub_82253F58, padInfoPlayerWhoHasThisButtonActive);

}  // namespace detip::native::pad

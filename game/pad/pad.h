#pragma once

// pad, native: the controllers (stage 1 game/pad): the XInput layer over platform::input, the rumble, the per frame
// history, the pad infos and the pad manager's stacks.

#include <cstdint>

#include "game/pad/pad_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::pad {

// The module's globals (made cleared on first use, as the guest's start cleared).
padHardwareXTL_s* padHardwareGetWorkspace();
padHardwareRumbleWorkspace_s* padHardwareRumbleGetWorkspace();
padManager_s* padManagerGetWorkspace();

// padFlags (0x820EA0E4): the status bit of each port.
uint32_t padGetFlag(uint32_t port);

// pad_hardware_xtl_main.cpp
void padHardwareInit();
void padHardwareTick(int32_t statusOnly);

// pad_hardware_xtl_rumble.cpp
void padHardwareRumbleReset();
void padHardwareRumbleTickAssets();
void padHardwareRumbleTickPad(uint32_t port);
void padHardwareRumbleExecAsset(const uint8_t* rumbleAid, const ml::mlVec* wp, float scale, int32_t pad, uint32_t hasLocalSource, app::appScene_s* scene);
int32_t meRumbleTick(meRumbleUnit_s* unit, float secs);
float meCalcDistanceLevel(const meRumbleUnit_s* unit, const meMotor_s* motor, const dbPadRumble_Motor_s* settings, const meController_s* controller);
void meApplyRumbleToSpecificController(meRumbleUnit_s* unit, uint8_t port);
void mePadHardwareRumbleEnd(uint32_t freeList);

// pad_hardware_xtl_state.cpp
void meUpdateWithState(padHistory_s* history, const XINPUT_STATE* state);
void meSetStick(float x, float y, padHistoryPage_s* page, uint32_t stick);

// pad_history.cpp
void padHistorySetup(padHistory_s* history);
void padHistoryUpdateWithReadAll(padHistory_s* history, uint32_t block);
void padHistoryUpdateWithBlank(padHistory_s* history);
void padHistoryUpdateWithPage(padHistory_s* history, const padHistoryPage_s* page);
int32_t padHistoryHasChanged(const padHistory_s* history);

// pad_info.cpp
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);
void padInfoUpdate(padInfo_s* pad);
void padInfoSetButtonsManual(padInfo_s* pad, uint32_t buttons);

// pad_info/pad_info_netsync.cpp (the net sync group's): every kind's reset, and the generic and net sync updates.
void padInfoReadAllReset(padInfo_s* info);
void padInfoGenericUpdate(padInfo_s* info);
void padInfoNetSyncUpdate(padInfo_s* info);

// pad_info/pad_info_player.cpp
int32_t padInfoGenericWhoHeldButton(padInfo_s* info, uint32_t buttons);
void padInfoPlayerUpdate(padInfo_s* info);
uint32_t padInfoPlayerIsControllerPresent(const padInfo_s* info);
int32_t padInfoPlayerWhoReleasedButton(padInfo_s* info, uint32_t buttons);
int32_t padInfoPlayerWhoPressedButton(padInfo_s* info, uint32_t buttons);
int32_t padInfoPlayerWhoHeldButton(padInfo_s* info, uint32_t buttons);
int32_t padInfoPlayerWhoHasThisButtonActive(padInfo_s* info, uint32_t buttons);

// pad_info/pad_info_readall.cpp
void padInfoReadAllUpdate(padInfo_s* info);
uint32_t padInfoReadAllGetPlayer(const padInfo_s* info);
void padInfoPlayerSetPlayer(padInfo_s* info, uint32_t player);
void padInfoReadAllSetBlock(padInfo_s* info, uint32_t block);
uint32_t padInfoReadAllIsControllerPresent(const padInfo_s* info);
int32_t padInfoReadAllWhoReleasedButton(padInfo_s* info, uint32_t buttons);
int32_t padInfoReadAllWhoPressedButton(padInfo_s* info, uint32_t buttons);
int32_t padInfoReadAllWhoHeldButton(padInfo_s* info, uint32_t buttons);
int32_t padInfoReadAllWhoHasThisButtonActive(padInfo_s* info, uint32_t buttons);

// pad_manager.cpp
void padManagerTick();
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);
int32_t padManagerIsActive(padInfo_s* pad);
int32_t padManagerIsActiveConnected(void** disconnectedPad, uint32_t unit);

// The page a history shows now.
inline padHistoryPage_s* CurrentPage(padHistory_s* history) {
  return &history->history[history->currentPage];
}

// meMakePageIndexSafe, inlined by the original: a page index brought into 0..1 (a negative index is moved up by pairs
// first).
inline int32_t MakePageIndexSafe(int32_t index) {
  if (index < 0) {
    const uint32_t pairs = (static_cast<uint32_t>(-1 - index) >> 1) + 1;
    index = static_cast<int32_t>(static_cast<uint32_t>(index) + (pairs << 1));
  }
  if (index >= kHistoryPages) {
    index -= index & ~1;
  }
  return index;
}

}  // namespace detip::native::pad

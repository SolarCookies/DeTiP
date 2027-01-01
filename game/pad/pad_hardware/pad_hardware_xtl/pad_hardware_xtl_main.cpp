// pad_hardware_xtl_main, native: the four controller ports, read once a frame into their histories through
// platform::input (the guest's XInput).

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pad/pad.h"
#include "platform/platform_input.h"

namespace detip::native::pad {

namespace {

constexpr uint32_t kErrorSuccess = 0;
constexpr uint32_t kErrorDeviceNotConnected = 1167;
constexpr uint16_t kRumbleUnitsAlloc = 8;

// padHardwareXTLXInputWrapGetState(user, state): XInputGetState over the platform's pad state.
uint32_t GetState(uint32_t user, XINPUT_STATE* state) {
  platform::input::PadState pad;
  if (!platform::input::GetPadState(user, pad)) {
    *state = XINPUT_STATE{};
    return kErrorDeviceNotConnected;
  }
  state->dwPacketNumber = pad.packet;
  state->Gamepad.wButtons = pad.buttons;
  state->Gamepad.bLeftTrigger = pad.leftTrigger;
  state->Gamepad.bRightTrigger = pad.rightTrigger;
  state->Gamepad.sThumbLX = pad.thumbLX;
  state->Gamepad.sThumbLY = pad.thumbLY;
  state->Gamepad.sThumbRX = pad.thumbRX;
  state->Gamepad.sThumbRY = pad.thumbRY;
  return kErrorSuccess;
}

}  // namespace

padHardwareXTL_s* padHardwareGetWorkspace() {
  static padHardwareXTL_s* const xtl = static_cast<padHardwareXTL_s*>(AllocateCleared(sizeof(padHardwareXTL_s)));
  return xtl;
}

uint32_t padGetFlag(uint32_t port) {
  static constexpr uint32_t kPadFlags[kHardwarePads] = {1, 2, 4, 8};
  return kPadFlags[port];
}

// padHardwareInit(): the four ports with blank histories, the rumble workspace enabled with an empty unit list (the
// inlined dsListAllocX(sizeof(meRumbleUnit_s), 8)), and a first read of the controllers.
void padHardwareInit() {
  padHardwareXTL_s& xtl = *padHardwareGetWorkspace();
  xtl.status = 0;
  xtl.insertion = 0;
  xtl.removal = 0;
  for (uint32_t port = 0; port < kHardwarePads; ++port) {
    padHardwareState_s* const state = static_cast<padHardwareState_s*>(gl::glMemAlloc(sizeof(padHardwareState_s)));
    xtl.pads[port] = state;
    state->handle = port;
    padHistorySetup(&xtl.pads[port]->history);
  }
  padHardwareRumbleWorkspace_s& rumble = *padHardwareRumbleGetWorkspace();
  rumble.units = nullptr;
  rumble.enabled = 1;
  uint8_t* const address = static_cast<uint8_t*>(gl::glMemAlloc(sizeof(meRumbleUnit_s) * kRumbleUnitsAlloc + ds::kListHeaderSize));
  ds::dsList_s* const units = reinterpret_cast<ds::dsList_s*>(address);
  uint8_t* const data = address + ds::kListHeaderSize;
  units->blockSize = sizeof(meRumbleUnit_s);
  units->allocSize = kRumbleUnitsAlloc;
  units->base = data;
  units->top = data;
  units->max = data + sizeof(meRumbleUnit_s) * kRumbleUnitsAlloc;
  units->listSize = 0;
  rumble.units = units;
  rumble.pause = 0;
  padHardwareTick(0);
}
DETIP_NATIVE(sub_82252868, padHardwareInit);

// padHardwareTick(statusOnly): plays the rumble, then reads every port: status gets the bit of each controller that
// answered. Unless statusOnly, a controller's state goes into its history, and an unplugged one gets a blank page.
void padHardwareTick(int32_t statusOnly) {
  padHardwareRumbleTickAssets();
  padHardwareXTL_s& xtl = *padHardwareGetWorkspace();
  xtl.status = 0;
  for (uint32_t port = 0; port < kHardwarePads; ++port) {
    padHardwareState_s* state = xtl.pads[port];
    XINPUT_STATE input;
    const uint32_t result = GetState(state->handle, &input);
    if (statusOnly == 0) {
      if (result == kErrorSuccess) {
        meUpdateWithState(&state->history, &input);
        xtl.status |= padGetFlag(port);
      } else if (result == kErrorDeviceNotConnected) {
        padHistoryUpdateWithBlank(&state->history);
      }
    } else if (result == kErrorSuccess) {
      xtl.status |= padGetFlag(port);
    }
    padHardwareRumbleTickPad(xtl.pads[port]->handle);
  }
}
DETIP_NATIVE(sub_82252940, padHardwareTick);

}  // namespace detip::native::pad

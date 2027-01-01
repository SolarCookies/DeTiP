#pragma once

// ui_xui_ingame_time, native: the garden clock scene's structure (stage 1 ui_xui_ingame_time.cpp). Fields keep the
// guest's order; the size is asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// Time (scene 136, 504 bytes on the guest): the clock's hands, countdown and face, where the scene was made, and whether
// the hands stand still.
struct uiTime_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle hourHand;    // +0x1D8 "hour_hand"
  uiXuiHandle minuteHand;  // +0x1DC "minute_hand"
  uiXuiHandle countdown;   // +0x1E0 "countdown"
  uiXuiHandle face;        // +0x1E4 "face"
  ml::mlVec home;          // +0x1E8 the scene's position as made
  int32_t frozen;          // +0x1F4 the hands stand still
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiTime_s) == 504 && offsetof(uiTime_s, home) == 488 && offsetof(uiTime_s, frozen) == 500);
#endif

}  // namespace detip::native::ui

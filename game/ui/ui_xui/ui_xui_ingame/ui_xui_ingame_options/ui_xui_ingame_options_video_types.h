#pragma once

// ui_xui_ingame_options_video, native: the struct of VideoOptions (scene 88, stage 1 ui_xui_ingame_options_video.cpp),
// the video options with the TV type chooser and the brightness and contrast sliders. Offsets in the comments are the
// guest's.

#include <cstddef>
#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// VideoOptions (488 bytes): the TV type chooser (which shows the type's name), the two sliders, and whether the code
// sets the brightness slider (its value changed notify then leaves the settings alone).
struct uiVideoOptions_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle chooserTv;          // +472 "chooser_TV"
  uiXuiHandle sliderBrightness;   // +476 "slider_Brightness"
  uiXuiHandle sliderContrast;     // +480 "slider_Contrast"
  uint8_t settingSlider;          // +484
  uint8_t unknown_485[3];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiVideoOptions_s) == 488 && offsetof(uiVideoOptions_s, chooserTv) == 472 && offsetof(uiVideoOptions_s, settingSlider) == 484);
#endif

}  // namespace detip::native::ui

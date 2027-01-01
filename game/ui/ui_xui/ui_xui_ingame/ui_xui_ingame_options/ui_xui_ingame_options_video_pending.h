#pragma once

// ui_xui_ingame_options_video, native: what the video options call that is not native yet (the audio options' pending
// header has the rest they share).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::draw {

// The display's gamma settings (drawGamma_s, 0x82C3A6B0, stage 1 game/draw/draw_offscreen.cpp): the TV type (+16, 0 to
// 4, 4 custom; the draw file calls it a changed flag), the brightness (+20, the ramp's offset) and the contrast (+24,
// the ramp's scale). Read and written inline. player_pending.h's drawGetGamma reads the same block, const, with +20 and
// +24 named the other way round.
uint32_t* drawGammaTvType();
float* drawGammaBrightness();
float* drawGammaContrast();

// MeTVBrightness (0x82BF2D44): the brightness of each of the five TV types. Read inline.
const float* drawGammaTvBrightness();

// meUpdate() (sub_82204410): every entry of the gamma ramp recalculated from the settings and given to the display.
void meUpdate();

}  // namespace detip::native::draw

namespace detip::native::ui {

// XuiElementHasFocus (sub_826B2B88). (As in ui_xui_ingame_competition_pending.h.)
int32_t uiXuiElementHasFocus(uiXuiHandle element);

}  // namespace detip::native::ui

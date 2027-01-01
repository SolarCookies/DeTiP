#pragma once

// desc, native: what the desc files call that has no native version yet, or whose only declarations sit in pending
// headers outside this folder. Declared only, with the guest symbol each stands for.

#include <cstdint>

namespace detip::native::draw {

// The display's gamma settings (drawGamma_s, 0x82C3A6B0): the TV type (+16, 4 custom), the brightness (+20) and the
// contrast (+24); the brightness of each TV type (MeTVBrightness, 0x82BF2D44); and meUpdate() (sub_82204410), the
// gamma ramp recalculated. (As in ui_xui_ingame_options_video_pending.h.)
uint32_t* drawGammaTvType();
float* drawGammaBrightness();
float* drawGammaContrast();
const float* drawGammaTvBrightness();
void meUpdate();

}  // namespace detip::native::draw

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in player_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::pinatascript {

// The bytes of a player's script stat array (the word at 0x83DBECA0 +8, the pinata script workspace's; stage 1
// pinatascript_player_stat). Read inline. Name proposed.
uint32_t pinatascriptPlayerStatGetArrayBytes();

}  // namespace detip::native::pinatascript

#pragma once

// ui_xui_ingame_credits, native: what the credits counter reads inline from data with no native accessor yet. Declared
// only, with the guest address each stands for.

#include <cstdint>

namespace detip::native::ui {

// The ui game's credits counts (0x83DC35E8, how many shows of the credits scene are open, and 0x83DC35EC, how many
// saving notices it shows), cleared by every new credits scene. Written inline. Native as file statics of ui_game.cpp
// (g_creditsShowCount, g_creditsSavingCount), which does not expose them yet.
uint32_t* uiGameGetCreditsShowCount();
uint32_t* uiGameGetCreditsSavingCount();

// The title safe area's right edge (the float at +64 of the block at 0x83A561A0, whose width and height
// entity_mind_pincam_pending.h reads as uiSafeAreaGetWidth and uiSafeAreaGetHeight). Read inline.
float uiSafeAreaGetRight();

}  // namespace detip::native::ui

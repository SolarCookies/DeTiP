#pragma once

// pinata avatar impact (from the IDB), native (stage 2): pinataavatarImpactInflictDamage (retail 0x82512AC0, never
// decompiled in stage 1 game/pinataavatar/pinataavatar_impact.cpp, converted straight from the IDB), and the word it
// reads that is not native yet.

#include <cstdint>

#include "game/avatar/avatar_types.h"

namespace detip::native::pinataavatar {

uint32_t pinataavatarImpactInflictDamage(avatar::avatarInst_s* avatar, uint32_t strength, uint32_t a);

}  // namespace detip::native::pinataavatar

namespace detip::native::ui {

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0; the IDB calls it the happy meter
// events held flag). Read inline. (As in cursor_marker_support.h.)
uint32_t uiTutorialGetReleased();

}  // namespace detip::native::ui

#pragma once

// debug splash, native only: the --water-splash test option (app/main.cpp). From a second of the run the game's water
// splash (scenePinataEffectCreateWaterSplash: the splash and its mist, and a ripple five times its size around it) is
// made where the shown cursor is, so a hidden test run reaches the perturbation effects' draws (the ripple's flat
// effect, the splash's distortion particles) without a pinata falling into water. Not part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --romance's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The splashes to make, from a list such as "80:1,82.5:2": the second of the run (fractions allowed), a colon and the
// splash's size. False when the list does not read; then none are made.
bool debugSplashConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugDisintegrateTick): each splash whose second has come is made
// at the shown cursor.
void debugSplashTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug

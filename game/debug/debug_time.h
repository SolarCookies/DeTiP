#pragma once

// debug time, native only: the --garden-time and --title-time test options (app/main.cpp). At a second of the run the
// garden's clock is put at an hour of the day, such as the evening, so a hidden test run can look at the garden under a
// low sun without waiting for the clock (120 clock seconds a real second, about twelve minutes a day) to get there; the
// title's clock likewise starts at an hour. Only the setting is the test's: the sun, the sky and the day's events follow
// the clock as the game moves them. Not part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --plant-seed's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The times to set, from a list such as "110:18.5,140:6": the second of the run, a colon and the hour of the day (0 to
// 24, fractions allowed). False when the list does not read; then none are set.
bool debugTimeConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugPlantTick): each setting whose second has come puts the
// garden's clock at its hour.
void debugTimeTick(garden::gardenMain_s* gardenMain);

// The --title-time option: the time of day the title screen starts at. The title's garden starts at noon, as every
// garden scene does (sceneMainPinataConstruct), and its level sets no time of its own; its clock then runs as a garden's
// does while the title is on screen (paused while the attract movies play), so the title turns to night only after
// minutes of waiting. "game", the default, leaves it so; "day" is noon, "night" midnight, or an hour of the day (0 to 24,
// fractions allowed). From there the clock runs on as the game runs it. False when the value does not read; then the
// game's start is kept.
bool debugTitleTimeConfigure(std::string_view value);

// Called as a garden's clock is made (gardenMainPostBackgroundConstruct): the title's garden clock put at the
// --title-time hour, each time the title is made.
void debugTitleTimeStart(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug

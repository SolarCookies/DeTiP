#pragma once

// debug action, native only: the --tool, --cursor-at, --action and --census test options (app/main.cpp), so a hidden
// test run can use the garden's tools as the player does and count what each copy of a two player game holds. Not part
// of the original game.
//
// --tool takes a tool out as the tool menu's hot swap does (cursorInstOpenToolEx). --action does what a press of a
// button menu slot does once the cursor is aimed: the slot's action sent to its avatar as ActionPreExecute (294) and
// then ActionExecute (295), with the first player's user, so the avatar and the cursor answer it their own way (the
// spade plays its swing and digs at the swing's action point, the watering can pours). The record sent is the slot's
// own, as the button menu shows it for that avatar (its hold kind and the words after the ability come from the
// avatar's juice action table); only when no slot of the menu shows the action is a bare record of the ability sent,
// which the log says. On a client the tools then send their tool actions to the host (cursorNetSyncSendToolAction)
// exactly as after a real press. --census logs every avatar of the garden's scene by tag, read from the scene's avatar
// list rather than the budget's counts, and the garden's ground as shares of its area (grass, soil, water and the
// rest), which pours and digging change, and the player's coins, level and points.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --romance's: in a recorded or replayed run they count
// from the main loop's first frame. Like --cursor-to, the options are not kept in a recording; a replay given the same
// options does the same on the same frames.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The tools to take out, from a list such as "120:spade,200:can:2": a second, a tool (cursor, can, spade, packet,
// fertiliser, bag, stick or camera, or its kind's number) and an optional level (1 when left out). False when the list
// does not read; then no tool is taken out.
bool debugToolConfigure(std::string_view list);

// The actions to press, from a list such as "130:34,140:29,150:7:65": a second, an action (the ability number the
// avatar's button menu slot holds: 33 a seed hole, 34 a pond hole, 35 and 36 their fills, 70 the scythe; 27 a watering
// can's pour, 29 its pour again, 30 its stop) and an optional tag: without one the action goes to the cursor's tool,
// with one to the avatar of that tag nearest the cursor. False when the list does not read; then nothing is pressed.
bool debugActionConfigure(std::string_view list);

// The points of the ground to put the cursor over, from a list such as "205:31.5:-39": a second and the point's x and
// z, so a tool acts on open ground (soil to dig) rather than on the avatar --cursor-to aims at. False when the list does
// not read.
bool debugCursorAtConfigure(std::string_view list);

// The seconds to count the garden's avatars at, from a list such as "260,300". False when the list does not read.
bool debugCensusConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugCameraToolTick): each place, tool, action and census whose
// second has come, once the garden has a shown cursor.
void debugActionTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug

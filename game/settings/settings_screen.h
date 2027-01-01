#pragma once

// settings screen, native only: the PC settings screen (stage 1 game_ui/pc_settings.cpp and its PC Settings UI
// Screen asset, docs/game_ui.md), in the look of the game's pip menu box: the game dimmed, the pip menu's pins hopping
// round a gold circuit board, its blue header, the page tabs standing on a monitor sunk into the board with its scan
// lines and band of light, the settings as the front end's olive list cells with their values in dark green LCDs and the
// sun ring cursor on the focused one, the focused setting's help on a paper strip, and the game's button prompts under
// the board (docs/native_settings.md).
//
// | Page     | What is on it |
// |----------|---------------|
// | Display  | window size, fullscreen, v-sync, the frame rate display |
// | Video    | the game's own TV type, brightness and contrast |
// | Audio    | the game's own sound effects, music and speech volumes; the master volume, mute, mute in background |
// | Controls | the game's own control style and camera look; mouse speed across and up and down, their inversion, the wheel's zoom speed |
// | Keys     | the keyboard and mouse binding of each pad control |
// | Cheats   | every setting of the settings' cheats section, as a switch (Skip Story Intro) |
//
// Two ways open it: PC Settings on the pause ring (the ring's top leaf, ui_xui_ingame_starmenu.cpp), and F11 anywhere.
// While it is open it holds the game's input (platform::input::SetPadsHeld: the game reads a pad with nothing pressed)
// and the pointer is free (the camera's mouse look lets go of the mouse). Up and down (the d-pad, the left stick or the
// arrow keys) move the focus; left and right change the value, A (Enter) steps it on, Y (Delete) puts back its
// default, LB and RB (Q and E, Page Up and Page Down) turn the page, and B (Escape) closes the screen. The mouse works
// too: a row under the pointer takes the focus, a click on the left half of its value steps it back and anywhere else
// on the row steps it on, the wheel scrolls, and a click on a tab opens its page. Closing writes the settings file when
// anything in it changed.
//
// The screen is drawn on ImGui's background draw list, so it is part of the game's frame (render/overlay/overlay.h),
// and the game's screenshots show it.

#include <functional>
#include <string_view>

struct ImFont;

namespace detip::native::settings {

// After the ImGui context is made (render_hud.cpp): the game's font added for the screen.
void settingsScreenInit();

// Once a frame inside the ImGui frame (render_hud.cpp): F11 opens or closes the screen; an open screen takes its input
// and is drawn.
void settingsScreenFrame();

// Opens the screen; `closed` runs once when it closes (the pause ring closing itself after it). An open screen is left
// as it is.
void settingsScreenOpen(std::function<void()> closed = {});

// Opens the screen at the page of a tab's title ("Budgets"), as settingsScreenOpen does (the journal's garden space page,
// docs/native_budget.md 10.1).
void settingsScreenOpenPage(std::string_view title, std::function<void()> closed = {});
bool settingsScreenIsOpen();

// A replay's close of the screen where its recording's closed (game/replay): the closed callback runs as it did then.
// A replay's screen never closes from the input itself (settings_screen.cpp, ReplayFrame).
void settingsScreenCloseForReplay();

// The game's font the screen draws with, for the program's other screens in its look (game/replay's continuation
// screen); null before settingsScreenInit.
ImFont* settingsScreenFont();

}  // namespace detip::native::settings

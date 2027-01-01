#pragma once

// settings game options, native only: the game's own options as the PC settings screen shows them (stage 1
// game_ui/game_options.h): what its Video Options and Audio Options scenes (88 and 89) and the pause ring's control
// leaves set. Each is read from and written to the game's own state as the game's own page writes it, and marks the
// game's options changed, so the game saves it with the player's profile as it does for its own pages; none is in the
// settings file.
//
// * Video: the TV type (CRT, LCD, Plasma, DLP, Custom), the brightness and the contrast (80 to 120, as the game shows
//   them), into the display's gamma (draw_offscreen.cpp) and applied with meUpdate, as VideoOptions does: a brightness
//   change makes the TV type Custom, a TV type change takes that type's brightness.
// * Audio: the sound effects, music and speech volumes (0 to 100%), into the saved volumes and their audio categories,
//   as AudioOptions does.
// * Controls: the control style (Advanced or Simple) and the camera look across and up and down (Normal or Reversed),
//   in the current player's profile and on the garden's cursor, as the pause ring's items run them
//   (StarMenuToggleControlOption). Outside a garden there is no player, so they cannot change ("In a garden only").

#include <functional>
#include <string>
#include <vector>

namespace detip::native::settings {

struct GameOption {
  std::string label;
  std::string help;
  std::vector<std::string> choices;  // a choice's labels by value (0, 1, ...); empty for a number
  double min = 0.0;                  // a number's range and step
  double max = 0.0;
  double step = 0.0;
  double shown = 1.0;    // a number is shown times this (brightness 1.0 as 100)
  bool percent = false;  // a number from 0 to 1 shown as a percentage
  double defaultValue = 0.0;
  std::function<double()> get;
  std::function<void(double)> set;
  std::function<bool()> available;  // null: always
  // A change kept in a recording as a game option (replayNoteGameOption); off for a row over the program's own
  // settings, whose changes settingsSet keeps.
  bool recorded = true;
};

std::vector<GameOption> settingsGameVideoOptions();
std::vector<GameOption> settingsGameAudioOptions();
std::vector<GameOption> settingsGameControlOptions();

// The garden's budget type as a game option (settings_budget_page.cpp, docs/native_budget.md 6.4): the Budgets page
// keeps its changes in a recording under this option's label, and a replay sets it again through it.
std::vector<GameOption> settingsGameBudgetOptions();

}  // namespace detip::native::settings

#pragma once

// The launcher: the window the player sees before the game starts (docs/native_launcher.md). It installs the game's files
// from the player's own disc image or folder with the installer, changes the PC settings, and
// starts the game. It stands on the platform layer, the renderer's core and Dear ImGui alone, as the game's own device and
// menus need the installed files: its window and its graphics device are gone again before the game makes its own.
//
//   launcher.cpp            whether it shows, its loop, its pages
//   launcher_window.h       the window, the device and ImGui, a frame at a time
//   launcher_style.h        its fonts, colours and controls
//   launcher_install.h      an install as it goes, and its page
//   launcher_installer.h    a run of the installer, as a program or as a thread
//   launcher_sources.h      the copies of the game found without a dialog
//   launcher_saves.h        on Android, the page that asks to keep the saves where they outlive the app
//   launcher_options.h      the options page, made from the program's own settings (game/settings/settings.h)

#include "app/app_options.h"

namespace detip::native::app::launcher {

// Whether this run starts with the launcher: when the player's setting says so, the game's files are missing or the player has to be
// asked about the saves, but never in a test run, a replay or a continuation after a crash. --launcher on or off decides it instead.
bool IsWanted(const ProgramOptions& options);

enum class Outcome {
  kPlay,  // go on and start the game
  kQuit,  // the player closed it
};

// Shows the launcher until the player starts the game or closes it. After the platform's start and settingsLoad, before
// anything reads the settings or the installed files. Where its window cannot be made it is passed over (kPlay) and the game's
// own start tells the player why.
Outcome Run(const ProgramOptions& options);

}  // namespace detip::native::app::launcher

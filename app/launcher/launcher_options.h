#pragma once

// The launcher's options page: the PC settings a player may want before the game starts, made from the program's own settings
// (game/settings/settings.h) with their labels, help and choices. The PC settings screen in the game has them all.

#include <cstddef>
#include <string>

namespace detip::native::app::launcher {

class OptionsPage {
 public:
  enum class Leaves { kNot, kToMain, kToPresets };
  // Draws it for a frame; where the player leaves it for, its changes then written.
  Leaves Draw();
  // How many groups of options it has, and which one shows: for the pictures of --launcher shots=<folder>.
  static size_t GroupCount();
  void ShowGroup(size_t group) { group_ = group; }

 private:
  size_t group_ = 0;
  std::string help_;  // of the option under the mouse or the keyboard's
};

}  // namespace detip::native::app::launcher

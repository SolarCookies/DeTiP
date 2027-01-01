#pragma once

// The launcher's page of a machine's graphics presets (game/settings/settings_devices.h), shown once by itself when the game's
// files are installed and from then on by the options page's button.

namespace detip::native::app::launcher {

class PresetsPage {
 public:
  // Whether this machine has presets, and whether the player has not been offered them yet.
  static bool HasPresets();
  static bool IsDue();
  // Draws it for a frame; true when the player leaves it, with one chosen or without, the choice written.
  bool Draw();
};

}  // namespace detip::native::app::launcher

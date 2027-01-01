#pragma once

// The launcher's page about the player's saves, on Android only (docs/native_android.md, Where saves are): they go with the app
// when it is uninstalled unless the player allows it the shared storage. Shown once by itself, before anything else, and from
// then on by the main page's warning.

#include <chrono>

namespace detip::native::app::launcher {

class SavesPage {
 public:
  // Whether the saves are in danger, and whether the player has yet to be asked about it.
  static bool HasWarning();
  static bool IsDue();
  // Draws it for a frame; true when the player leaves it, with the saves in the shared storage or without.
  bool Draw();
  // Shows what a player who did not allow it sees.
  void ShowRefused() { is_refused_ = true; }

 private:
  // Whether the player has allowed it and the saves are there; looked at now and then.
  bool IsKept();
  void Leave();

  bool is_refused_ = false;
  std::chrono::steady_clock::time_point looked_;
};

}  // namespace detip::native::app::launcher

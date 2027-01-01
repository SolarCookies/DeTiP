#pragma once

// platform Switch: the files packed into the program (platform_files.cpp), the console's sleep (platform_window.cpp) and its
// on-screen keyboard (platform_switch_keyboard.cpp), on the Switch only (docs/native_switch.md).

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace detip::native::platform {

// The folder of what the .nro ships with, its data and shaders, read out of the .nro itself. The first call opens it; empty
// (logged) when that fails.
std::filesystem::path SwitchPackedFiles();

// Whether the console may go to sleep by itself when nobody presses anything.
void SwitchSetAutoSleep(bool allowed);

// The console's own on-screen keyboard (platform_switch_keyboard.cpp), a screen of the system's that holds the program until the
// player is done: what they typed, or nullopt when they backed out. The texts are UTF-8, the length in characters.
struct SwitchKeyboardText {
  std::string title;
  std::string description;
  std::string text;  // what it starts with
  uint32_t maxLength = 0;
  bool masked = false;
};
std::optional<std::string> SwitchAskKeyboard(const SwitchKeyboardText& request);

}  // namespace detip::native::platform

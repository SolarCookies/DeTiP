#pragma once

// app options, native only: the options of the command line, in one table (app_options.cpp) that reading them and --help
// both work from. The test options that change the game are listed by debug_options.cpp and shown and read with the rest.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

#include "assets/assets.h"
#include "game/render/render_device.h"
#include "game/replay/replay.h"
#include "platform/platform.h"

namespace detip::native::app {

// What the command line says. A text is empty where it says nothing; main.cpp gives each to the part that reads it, once the
// platform is up and can log what does not read.
struct ProgramOptions {
  platform::PlatformOptions platform;
  assets::ServiceOptions assets;
  render::RenderDeviceOptions render;
  replay::replayOptions_s replay;
  std::filesystem::path settingsFolder;
  // The PC settings held for this run.
  std::string_view fps;
  std::string_view vsync;
  std::string_view fullscreen;
  std::string_view window;
  std::string_view renderer;
  std::string_view streamedAssets;
  std::string_view navDebug;
  // The picture.
  std::string_view renderDriver;
  std::string_view lightTest;
  std::string_view resizes;
  std::string_view drags;
  std::string_view launcher;
  std::string_view device;
  // Test runs.
  std::string_view screenshots;
  std::string_view input;
  std::string_view budgetDumps;
  std::string_view censuses;
  uint32_t quitSeconds = 0;
  uint32_t crashTestSeconds = 0;
  bool scriptTrace = false;
  // Debugging.
  std::string_view pointerDebug;
  std::string_view memoryFill;
  std::string_view frameStats;
};

// The exit code of a run its command line ended before the game started: --help, or an option that cannot be read.
inline constexpr int kExitOptions = 9;

// Reads the command line. None to go on, else the exit code to end with: --help printed every option, or the first one that
// is not known or lacks its value was named. Nothing is opened or written, and the texts read point into argv.
std::optional<int> ReadOptions(int argc, char** argv, ProgramOptions& options);

}  // namespace detip::native::app

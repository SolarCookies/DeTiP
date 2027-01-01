#include "game/modding/ui/ui_window.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>

#include <imgui.h>

#include "assets/asset_made_store.h"
#include "fabric/names.h"
#include "fabric/ui/library.h"
#include "fabric/ui/mods_ui.h"
#include "fabric/ui/workspace.h"
#include "game/modding/modding.h"
#include "game/modding/ui/ui_program.h"
#include "game/modding/ui/ui_shapes.h"
#include "game/modding/ui/ui_test.h"
#include "game/replay/replay.h"
#include "game/settings/settings_screen.h"
#include "game/thread/thread.h"
#include "game/video/video.h"
#include "platform/platform_guide.h"
#include "platform/platform_input.h"
#include "platform/platform_input_script.h"
#include "platform/platform_log.h"

namespace detip::native::modding::ui {

namespace {

namespace input = platform::input;

// The text's height: this many lines to the window, within what is easy to read.
constexpr float kLines = 72.0f;
constexpr float kSmallestText = 14.0f;
constexpr float kLargestText = 24.0f;
constexpr double kLongMs = 100.0;    // the windows' part of a frame that the log tells of
constexpr uint32_t kGameThread = 0;  // the slot of the thread the game runs on
// What letters ImGui's own font lacks are drawn with: the installed font with the most of them.
constexpr const char* kOtherLetters = "aid_fontcachesbm_pinata_japanese";

struct State {
  fabric::ui::Job<bool> reading;  // of the mods folder, before there are windows
  std::unique_ptr<fabric::ui::ModsUi> windows;
  ImFont* font = nullptr;
  bool open = false;
};

State& TheState() {
  static State state;
  return state;
}

ImFont* AddFont() {
  ImFontAtlas* const atlas = ImGui::GetIO().Fonts;
  ImFont* const font = atlas->AddFontDefaultVector();
  const assets::Index& index = assets::ServiceIndex();
  const int32_t row = index.FindName(kOtherLetters);
  if (row >= 0) {
    ImFontConfig config;
    config.MergeMode = true;
    config.Flags = ImFontFlags_NoLoadError;
    atlas->AddFontFromFileTTF(fabric::Utf8(assets::ServiceContent() / index.Row(static_cast<uint32_t>(row)).file).c_str(), 0.0f, &config);
  }
  return font;
}

// Another of the program's own screens holds the pads as well, and lets go of them itself.
bool HeldByAnother() {
  return settings::settingsScreenIsOpen() || platform::guide::IsOpen() || replay::replayCheckpointsScreenOpen();
}

void Open(State& state) {
  if (state.windows) {
    state.windows->Opened();
  } else if (!state.reading.Running()) {
    // Read once for nothing: the windows then find every file in the system's memory, however slow the disk is.
    state.reading.Start([folder = ModsFolder()] {
      const fabric::ui::Workspace read(folder);
      return true;
    });
  }
  state.open = true;
}

// The windows, once the mods folder was read. False until then, with a word about it in their place.
bool HasWindows(State& state) {
  if (state.windows) {
    return true;
  }
  if (!state.reading.Take()) {
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::Begin("##reading", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextUnformatted("Reading the mods");
    ImGui::End();
    return false;
  }
  const auto start = std::chrono::steady_clock::now();
  // The tiles and lists are dragged from: only a window's title moves the window.
  ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
  state.font = AddFont();
  DeclareShapes();
  state.windows = std::make_unique<fabric::ui::ModsUi>(MakeProgram(), ModsFolder());
  platform::LogInfo("mods: the windows are open on {}, made in {:.0f} ms", fabric::Utf8(ModsFolder()), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
  return true;
}

void Close(State& state) {
  state.open = false;
  if (!HeldByAnother()) {
    input::SetPadsHeld(false);
  }
}

// ImGui has the keys while one of its windows is typed into, and a run's script presses keys ImGui never sees.
bool KeyPressed() {
  return ImGui::IsKeyPressed(ImGuiKey_F10, false) || (input::InputScriptLoaded() && input::KeyPressed(input::Key::kF10));
}

// Such a frame is drawn from the middle of the game's reading of an asset, or from the thread of the logos while the game's
// own reads: a window that opens an asset then would be asked for its next frame before this one is done.
bool GameIsLoading() {
  return thread::threadCurrentOwner() != kGameThread || *video::videoMainGetLoadingScreenUsers() > 0;
}

}  // namespace

void Frame() {
  State& state = TheState();
  if (replay::replayPlaying() || GameIsLoading()) {
    return;
  }
  if (KeyPressed()) {
    state.open ? Close(state) : Open(state);
  }
  if (testAsked() && !state.open && testOpens()) {
    Open(state);
  }
  if (!state.open) {
    return;
  }
  // Every frame, as another screen that closes lets go of the pads.
  input::SetPadsHeld(true);
  if (!HasWindows(state)) {
    return;
  }
  if (testAsked()) {
    testFrame(*state.windows);
  }
  if (!state.windows->Draw(state.font, std::clamp(ImGui::GetIO().DisplaySize.y / kLines, kSmallestText, kLargestText))) {
    Close(state);
  }
  if (const fabric::ui::ModsUi::Times& times = state.windows->times(); times.all() >= kLongMs) {
    platform::LogInfo("mods: the windows took {:.0f} ms of a frame: {:.0f} pictures, {:.0f} the main window, {:.0f} editors and viewers, {:.0f} thumbnails", times.all(), times.pictures, times.main, times.editors, times.thumbnails);
  }
}

bool IsOpen() {
  return TheState().open;
}

void Shutdown() {
  State& state = TheState();
  if (state.windows && state.windows->Changed()) {
    platform::LogWarn("mods: the windows had changes that were never saved");
  }
  state = {};
}

}  // namespace detip::native::modding::ui

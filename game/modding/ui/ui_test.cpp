#include "game/modding/ui/ui_test.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "core/number_text.h"
#include "fabric/ui/mods_ui.h"
#include "game/modding/modding.h"
#include "game/render/render_screenshots.h"
#include "platform/platform_log.h"
#include "platform/platform_process.h"
#include "render/overlay/overlay.h"

namespace detip::native::modding::ui {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kNoButton = -1;
const Clock::time_point kProgramStart = Clock::now();

struct Step {
  double second = 0.0;
  std::string what;
  std::string which;
};

struct Test {
  std::vector<Step> steps;  // still to do, in their order
  int held = kNoButton;     // the button a drag still holds, until ImGui has seen the mouse where it ends
  ImVec2 held_to;
  double late = 0.0;        // how long they have been held up, by a game that took longer to start than the steps allow
};

// False for text that isn't a step.
bool ReadStep(std::string_view text, Step& step) {
  const size_t colon = text.find(':');
  if (colon == std::string_view::npos || NumberFromChars(text.data(), text.data() + colon, step.second).ec != std::errc()) {
    return false;
  }
  text.remove_prefix(colon + 1);
  const size_t equals = std::min(text.find('='), text.size());
  step.what = text.substr(0, equals);
  step.which = text.substr(std::min(equals + 1, text.size()));
  return !step.what.empty();
}

Test ReadTest() {
  Test test;
  const std::vector<std::string> arguments = platform::CommandLine();
  const auto option = std::find(arguments.begin(), arguments.end(), kModsUiOption);
  if (option == arguments.end() || option + 1 == arguments.end()) {
    return test;
  }
  const std::string_view list = *(option + 1);
  for (size_t at = 0; at < list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Step step;
    if (ReadStep(list.substr(at, end - at), step)) {
      test.steps.push_back(std::move(step));
    } else {
      platform::LogWarn("{}: {} is not a second, a colon and what to open", kModsUiOption, list.substr(at, end - at));
    }
    at = end + 1;
  }
  if (!test.steps.empty()) {
    render::overlay::SetToolsInFrame(true);
  }
  return test;
}

Test& TheTest() {
  static Test test = ReadTest();
  return test;
}

double Now() { return std::chrono::duration<double>(Clock::now() - kProgramStart).count(); }

bool Due(const Step& step) { return Now() >= step.second + TheTest().late; }

// Turns the mouse's wheel down over where the editors open.
void Scroll(float notches) {
  ImGuiIO& io = ImGui::GetIO();
  io.AddMousePosEvent(io.DisplaySize.x * 0.65f, io.DisplaySize.y * 0.6f);
  io.AddMouseWheelEvent(0.0f, -notches);
}

// Turns the wheel up at a place: its two shares, and the notches after them.
void Wheel(const std::vector<float>& shares) {
  ImGuiIO& io = ImGui::GetIO();
  if (shares.size() < 3) {
    return;
  }
  io.AddMousePosEvent(io.DisplaySize.x * shares[0], io.DisplaySize.y * shares[1]);
  io.AddMouseWheelEvent(0.0f, shares[2]);
}

// "0.4;0.55" and longer: places in the picture, as shares of it.
std::vector<float> ReadShares(std::string_view text) {
  std::vector<float> shares;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(';', at), text.size());
    shares.push_back(std::strtof(std::string(text.substr(at, end - at)).c_str(), nullptr));
    at = end + 1;
  }
  return shares;
}

// Presses the mouse at one place and moves it to another, the same for a click. ImGui takes a move and a button's release in
// one frame, and a slider passes over such a move: the button is let go of in a frame after it.
void Drag(const std::vector<float>& shares, int button) {
  ImGuiIO& io = ImGui::GetIO();
  if (shares.size() < 2) {
    return;
  }
  const size_t to = shares.size() < 4 ? 0 : 2;
  io.AddMousePosEvent(io.DisplaySize.x * shares[0], io.DisplaySize.y * shares[1]);
  io.AddMouseButtonEvent(button, true);
  io.AddMousePosEvent(io.DisplaySize.x * shares[to], io.DisplaySize.y * shares[to + 1]);
  TheTest().held = button;
  TheTest().held_to = ImVec2(io.DisplaySize.x * shares[to], io.DisplaySize.y * shares[to + 1]);
}

// Lets go of what a drag holds, once this frame's windows have the mouse where the drag ends.
void LetGo(Test& test) {
  ImGuiIO& io = ImGui::GetIO();
  if (test.held != kNoButton && ImGui::IsMouseDown(test.held) && std::abs(io.MousePos.x - test.held_to.x) <= 1.0f && std::abs(io.MousePos.y - test.held_to.y) <= 1.0f) {
    io.AddMouseButtonEvent(std::exchange(test.held, kNoButton), false);
  }
}

// False to be asked again next frame: the list of the game's files is still being read.
bool Do(fabric::ui::ModsUi& windows, const Step& step) {
  if (step.what == "mods") {
    windows.ShowMods();
  } else if (step.what == "content") {
    windows.ShowContent(step.which);
  } else if (step.what == "search") {
    windows.Search(step.which);
  } else if (step.what == "edit") {
    if (!windows.Edit(step.which)) {
      platform::LogWarn("{}: no mod has {}", kModsUiOption, step.which);
    }
  } else if (step.what == "view" || step.what == "thing") {
    if (!windows.GameListed()) {
      return false;
    }
    if (!(step.what == "view" ? windows.View(step.which) : windows.ViewThing(step.which))) {
      platform::LogWarn("{}: the game has no {}", kModsUiOption, step.which);
    }
  } else if (step.what == "close") {
    windows.editors().CloseAll();
  } else if (step.what == "click" || step.what == "drag") {
    Drag(ReadShares(step.which), ImGuiMouseButton_Left);
  } else if (step.what == "rightdrag") {
    Drag(ReadShares(step.which), ImGuiMouseButton_Right);
  } else if (step.what == "middledrag") {
    Drag(ReadShares(step.which), ImGuiMouseButton_Middle);
  } else if (step.what == "wheel") {
    Wheel(ReadShares(step.which));
  } else if (step.what == "shot") {
    render::renderScreenshotsRequestThumbnail(step.which, static_cast<uint32_t>(ImGui::GetIO().DisplaySize.x), static_cast<uint32_t>(ImGui::GetIO().DisplaySize.y));
  } else if (step.what == "scroll") {
    Scroll(std::strtof(step.which.c_str(), nullptr));
  } else {
    platform::LogWarn("{}: {} is nothing it can open", kModsUiOption, step.what);
  }
  return true;
}

}  // namespace

bool testAsked() {
  return !TheTest().steps.empty();
}

bool testOpens() {
  return testAsked() && Due(TheTest().steps.front());
}

void testFrame(fabric::ui::ModsUi& windows) {
  Test& test = TheTest();
  std::vector<Step>& steps = test.steps;
  LetGo(test);
  while (!steps.empty() && Due(steps.front()) && Do(windows, steps.front())) {
    platform::LogInfo("{}: {} {} done", kModsUiOption, steps.front().what, steps.front().which);
    test.late = std::max(test.late, Now() - steps.front().second);
    steps.erase(steps.begin());
  }
}

}  // namespace detip::native::modding::ui

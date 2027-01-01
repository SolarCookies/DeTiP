// settings screen, native only: the PC settings screen (settings_screen.h).

#include "game/settings/settings_screen.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "game/replay/replay.h"
#include "game/settings/settings.h"
#include "game/settings/settings_budget_page.h"
#include "game/settings/settings_canvas.h"
#include "game/settings/settings_cursor_page.h"
#include "game/settings/settings_font.h"
#include "game/settings/settings_game_options.h"
#include "game/settings/settings_preview.h"
#include "game/settings/settings_refs.h"
#include "game/settings/settings_row.h"
#include "platform/platform_guide.h"
#include "platform/platform_input.h"
#include "platform/platform_input_bindings.h"
#include "platform/platform_log.h"

namespace detip::native::settings {

namespace {

namespace input = platform::input;
using Clock = std::chrono::steady_clock;

// The layout, stage 1's PC Settings UI Screen (TiP/UI/PCSettings) and its OptionRow widget, in the game's 1280 by 720
// units: the board six rows high, a little lower and shorter than the game's pip box so the pins' heads stay on the
// screen and clear of the prompts.
constexpr ImVec2 kBoardMin{196.0f, 58.0f};
constexpr ImVec2 kBoardMax{1084.0f, 598.0f};
constexpr ImVec2 kHeaderMin{258.0f, 104.0f};
constexpr ImVec2 kHeaderMax{1022.0f, 150.0f};
constexpr ImVec2 kTabsMin{258.0f, 160.0f};
constexpr ImVec2 kTabsMax{1022.0f, 192.0f};
constexpr ImVec2 kMonitorMin{258.0f, 192.0f};
constexpr ImVec2 kMonitorMax{1022.0f, 556.0f};
constexpr float kMonitorRounding = 12.0f;
constexpr ImVec2 kRowsMin{270.0f, 204.0f};
constexpr float kRowsWidth = 740.0f;
constexpr float kRowHeight = 42.0f;
constexpr float kRowGap = 6.0f;
constexpr int kRowsShown = 6;
constexpr float kCellInset = 34.0f;    // the cell in from the row's left, for the sun ring
constexpr float kLabelInset = 24.0f;   // the label in from the cell's left
constexpr float kValueWidth = 290.0f;  // the value's LCD, in from the cell's right
constexpr float kValueHeight = 32.0f;
constexpr float kValueInset = 5.0f;
constexpr ImVec2 kHelpMin{270.0f, 496.0f};
constexpr ImVec2 kHelpMax{1010.0f, 544.0f};
constexpr float kHelpInsetX = 14.0f;
constexpr float kHelpInsetY = 6.0f;
constexpr float kComparisonInset = 12.0f;  // the comparison's pictures in from the monitor's sides and bottom
constexpr float kPromptsTop = 654.0f;
constexpr float kFontPixels = 22.0f;

// Held directions repeat as the game's lists do; the pad is left alone while a key or mouse button is held and a moment
// after, as the keyboard and mouse also play the pad (a key arrives both as itself and, through the bindings, as a
// button), so each press counts once.
constexpr double kRepeatDelay = 0.4;
constexpr double kRepeatInterval = 0.1;
constexpr double kKeyboardQuiet = 1.0 / 3.0;
constexpr int16_t kStickPushed = 16000;

// The frame's navigation.
struct Nav {
  bool up = false, down = false, left = false, right = false;
  bool accept = false, back = false, reset = false;
  bool prevPage = false, nextPage = false;
  bool compare = false;
};

std::string NumberText(double value) {
  std::string text = std::format("{:.2f}", value);
  while (text.back() == '0') {
    text.pop_back();
  }
  if (text.back() == '.') {
    text.pop_back();
  }
  return text;
}

double Stepped(double value, int direction, double step, double min, double max) {
  const double next = std::clamp(value + step * direction, min, max);
  return std::clamp(std::round(next / step) * step, min, max);
}

double ParsedNumber(const std::string& text) {
  return std::strtod(text.c_str(), nullptr);
}

class SettingRow final : public Row {
 public:
  explicit SettingRow(Setting& setting) : setting_(setting) {}

  std::string Label() const override { return setting_.label; }
  const Setting* Source() const override { return &setting_; }

  std::string Value() const override {
    const std::string& text = setting_.Value();
    switch (setting_.kind) {
      case SettingKind::kBool:
        return text == "true" ? "On" : "Off";
      case SettingKind::kNumber:
        return setting_.percent ? std::format("{}%", std::lround(ParsedNumber(text) * 100.0)) : NumberText(ParsedNumber(text));
      case SettingKind::kChoice:
        for (const SettingChoice& choice : setting_.choices) {
          if (choice.value == text) {
            return choice.label;
          }
        }
        return text;
      case SettingKind::kBinding:
      case SettingKind::kText:
        return text;
    }
    return text;
  }

  std::string Help() const override {
    if (std::string why; setting_.available != nullptr && !setting_.available(&why)) {
      return why + " " + setting_.help;
    }
    return setting_.override ? "Given on the command line for this run; a change here replaces it. " + setting_.help : setting_.help;
  }

  bool Changeable() const override { return setting_.available == nullptr || setting_.available(nullptr); }

  void Step(int direction) override {
    if (!Changeable()) {
      return;
    }
    const std::string& text = setting_.Value();
    switch (setting_.kind) {
      case SettingKind::kBool:
        settingsSet(setting_.name, text == "true" ? "false" : "true");
        return;
      case SettingKind::kNumber:
        settingsSet(setting_.name, NumberText(Stepped(ParsedNumber(text), direction, setting_.step, setting_.min, setting_.max)));
        return;
      case SettingKind::kChoice: {
        const int count = static_cast<int>(setting_.choices.size());
        const auto at = std::ranges::find(setting_.choices, text, &SettingChoice::value);
        // A value the list lacks (a size from the file) steps to the list's first or last.
        const int index = at == setting_.choices.end() ? (direction > 0 ? -1 : 0) : static_cast<int>(at - setting_.choices.begin());
        settingsSet(setting_.name, setting_.choices[static_cast<size_t>((index + direction + count) % count)].value);
        return;
      }
      case SettingKind::kBinding:
      case SettingKind::kText:
        return;
    }
  }

  void Reset() override {
    if (Changeable()) {
      settingsSet(setting_.name, setting_.defaultText);
    }
  }

 private:
  Setting& setting_;
};

// One of the game's own options (settings_game_options.h).
class GameRow final : public Row {
 public:
  explicit GameRow(GameOption option) : option_(std::move(option)) {}

  std::string Label() const override { return option_.label; }

  std::string Value() const override {
    const double value = option_.get();
    if (!option_.choices.empty()) {
      const size_t index = static_cast<size_t>(std::clamp(value, 0.0, double(option_.choices.size() - 1)));
      return option_.choices[index];
    }
    if (option_.percent) {
      return std::format("{}%", std::lround(value * 100.0));
    }
    return std::to_string(std::lround(value * option_.shown));
  }

  std::string Help() const override { return Frozen() ? "In a garden only. " + option_.help : option_.help; }
  bool Changeable() const override { return option_.max > option_.min && !Frozen(); }

  void Step(int direction) override {
    if (!Changeable()) {
      return;
    }
    const double value = option_.get();
    if (!option_.choices.empty()) {
      const int count = static_cast<int>(option_.choices.size());
      Set(double((static_cast<int>(value) + direction + count) % count));
    } else {
      Set(Stepped(value, direction, option_.step, option_.min, option_.max));
    }
  }

  void Reset() override {
    if (Changeable()) {
      Set(option_.defaultValue);
    }
  }

 private:
  bool Frozen() const { return option_.available && !option_.available(); }

  // The option set, and kept in a recording (game/replay).
  void Set(double value) {
    option_.set(value);
    if (option_.recorded) {
      replay::replayNoteGameOption(option_.label, value);
    }
  }

  GameOption option_;
};

// A pad control's keyboard and mouse binding.
class BindingRow final : public Row {
 public:
  explicit BindingRow(Setting& setting) : setting_(setting) {}

  std::string Label() const override { return setting_.label; }

  std::string Value() const override {
    std::string text = setting_.Value();
    if (text.empty()) {
      return "None";
    }
    for (size_t comma = text.find(','); comma != std::string::npos; comma = text.find(',', comma + 2)) {
      text.insert(comma + 1, " ");
    }
    return text;
  }

  std::string Help() const override { return setting_.help; }
  bool Changeable() const override { return true; }
  void Step(int) override {}
  void Reset() override { settingsSet(setting_.name, setting_.defaultText); }
  Setting* Binding() override { return &setting_; }

 private:
  Setting& setting_;
};

// A page: its tab's title and its rows, made when it opens (the game's options read their state as they draw). A page
// whose rows change with its values is made again every frame; one may draw beside the board too.
struct Page {
  std::string_view title;
  void (*make)(std::vector<std::unique_ptr<Row>>& rows);
  bool rebuilds = false;
  void (*beside)(Canvas& canvas) = nullptr;
};

void AddSettings(std::vector<std::unique_ptr<Row>>& rows, std::initializer_list<std::string_view> names) {
  for (const std::string_view name : names) {
    if (Setting* setting = settingsFind(name)) {
      rows.push_back(std::make_unique<SettingRow>(*setting));
    }
  }
}

void AddGameOptions(std::vector<std::unique_ptr<Row>>& rows, std::vector<GameOption> options) {
  for (GameOption& option : options) {
    rows.push_back(std::make_unique<GameRow>(std::move(option)));
  }
}

// The Display page.
void DisplayRows(std::vector<std::unique_ptr<Row>>& rows) {
  AddSettings(rows, {kWindowSize, kFullscreen, kResolution, kAspectRatio, kAspectLetterbox, kVsync, kFrameLimit, kShowFps, kLauncher});
}

// The Graphics page: the improved lighting's rows first, shown only while the Renderer is Deferred on a device that draws
// it (docs/native_deferred.md 11.8), then the quality options.
void GraphicsRows(std::vector<std::unique_ptr<Row>>& rows) {
  if (const Setting* improved = settingsFind(kImprovedLighting); improved != nullptr && improved->available != nullptr && improved->available(nullptr)) {
    AddSettings(rows, {kImprovedLighting, kGardenLights, kEmissiveLights, kMoonlitNights, kCursorLight, kCursorColourGlow, kSoftShadows, kSoftOcclusion, kPaperLight, kSkyAndFog, kSoftBloom});
  }
  AddSettings(rows, {kAntiAliasing, kShadowResolution, kGrassLayers, kFurLayers, kFurStyle, kFurPhysics, kLodDistance, kFurLodDistance, kPatternDetail, kMembraneMotion, kBloom, kDepthOfField, kScreenEffects});
}

constexpr Page kPages[] = {
    {"Display", DisplayRows},
    {"Graphics", GraphicsRows},
    {"Performance", [](std::vector<std::unique_ptr<Row>>& rows) { AddSettings(rows, {kRenderer, kDeferredPass, kRayTracing, kRayShadows, kRayOcclusion, kRayBounce, kRayLights, kRayReflections, kStreamedAssets}); }},
    {"Online", [](std::vector<std::unique_ptr<Row>>& rows) { AddSettings(rows, {kLive, kLiveServer, kSystemLink}); }},
    {"Video", [](std::vector<std::unique_ptr<Row>>& rows) { AddGameOptions(rows, settingsGameVideoOptions()); }},
    {"Audio",
     [](std::vector<std::unique_ptr<Row>>& rows) {
       AddGameOptions(rows, settingsGameAudioOptions());
       AddSettings(rows, {kMasterVolume, kMute, kMuteInBackground});
     }},
    {"Controls",
     [](std::vector<std::unique_ptr<Row>>& rows) {
       AddGameOptions(rows, settingsGameControlOptions());
       AddSettings(rows, {kRumble, kMouseSpeedAcross, kMouseSpeedUpDown, kInvertMouseAcross, kInvertMouseUpDown, kWheelZoomSpeed});
     }},
    {"Keys",
     [](std::vector<std::unique_ptr<Row>>& rows) {
       for (Setting& setting : settingsAll()) {
         if (setting.kind == SettingKind::kBinding) {
           rows.push_back(std::make_unique<BindingRow>(setting));
         }
       }
     }},
    {"Cursor", [](std::vector<std::unique_ptr<Row>>& rows) { AddGameOptions(rows, settingsCursorPageRows()); }, true, settingsCursorPageDrawBeside},
    {"Budgets", settingsBudgetPageRows, true, settingsBudgetPageDrawBeside},
    {"Gameplay", [](std::vector<std::unique_ptr<Row>>& rows) { AddSettings(rows, {kVisitRequirements, kLargeDigArea, kMoreBags}); }},
    {"Cheats",
     [](std::vector<std::unique_ptr<Row>>& rows) {
       for (Setting& setting : settingsAll()) {
         if (setting.name.starts_with(kCheatsSection) && setting.name[kCheatsSection.size()] == '.') {
           rows.push_back(std::make_unique<SettingRow>(setting));
         }
       }
     }},
};
constexpr int kPageCount = static_cast<int>(std::size(kPages));

// The pad's directions and buttons the screen reads, as bits of PadState::buttons plus the left stick as the d-pad.
uint16_t PadButtons() {
  uint16_t buttons = 0;
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    input::PadState pad;
    if (!input::GetMenuPadState(user, pad)) {
      continue;
    }
    buttons |= pad.buttons;
    if (pad.thumbLY > kStickPushed) buttons |= input::pad_button::kDpadUp;
    if (pad.thumbLY < -kStickPushed) buttons |= input::pad_button::kDpadDown;
    if (pad.thumbLX < -kStickPushed) buttons |= input::pad_button::kDpadLeft;
    if (pad.thumbLX > kStickPushed) buttons |= input::pad_button::kDpadRight;
  }
  return buttons;
}

bool AnyKeyOrButtonDown() {
  for (uint32_t key = 1; key < input::kKeyCount; ++key) {
    if (input::KeyDown(static_cast<input::Key>(key))) {
      return true;
    }
  }
  for (uint32_t button = 0; button < input::kMouseButtonCount; ++button) {
    if (input::MouseButtonDown(static_cast<input::MouseButton>(button))) {
      return true;
    }
  }
  return false;
}

bool IsModifier(input::Key key) {
  return key >= input::Key::kLeftCtrl && key <= input::Key::kRightGui;
}

// The chord pressed this frame for a binding being listened for, as binding text; empty for none. Escape is the
// listening's cancel, so it is never taken.
std::string PressedChord(input::PadControl control) {
  std::string modifiers;
  const uint8_t held = input::ModifiersHeld();
  if ((held & input::kModCtrl) != 0) modifiers += "Ctrl+";
  if ((held & input::kModAlt) != 0) modifiers += "Alt+";
  if ((held & input::kModShift) != 0) modifiers += "Shift+";
  std::string name;
  for (uint32_t index = 1; index < input::kKeyCount && name.empty(); ++index) {
    const auto key = static_cast<input::Key>(index);
    if (key != input::Key::kEscape && !IsModifier(key) && input::KeyPressed(key)) {
      name = input::KeyName(key);
    }
  }
  constexpr std::pair<input::MouseButton, std::string_view> kMouse[] = {{input::MouseButton::kLeft, "LMB"}, {input::MouseButton::kRight, "RMB"}, {input::MouseButton::kMiddle, "MMB"}, {input::MouseButton::kX1, "Mouse4"}, {input::MouseButton::kX2, "Mouse5"}};
  for (const auto& [button, label] : kMouse) {
    if (name.empty() && input::MouseButtonPressed(button)) {
      name = label;
    }
  }
  if (name.empty() && input::Mouse().wheelY != 0.0f) {
    name = input::Mouse().wheelY > 0.0f ? "WheelUp" : "WheelDown";
  }
  if (name.empty()) {
    return {};
  }
  // The left stick's directions walk; their defaults list the same key with Shift held too, for the sprint.
  const bool walk = control >= input::PadControl::kLeftStickUp && control <= input::PadControl::kLeftStickRight;
  if (walk && modifiers.empty()) {
    return std::format("{},Shift+{}", name, name);
  }
  return modifiers + name;
}

class Screen {
 public:
  void Init() {
    // ImGui's own font stays the first, the default the frame rate display draws with.
    ImFontAtlas* fonts = ImGui::GetIO().Fonts;
    if (fonts->Fonts.empty()) {
      fonts->AddFontDefault();
    }
    font_ = settingsFontAdd(fonts, kFontPixels);
  }

  bool IsOpen() const { return open_; }
  ImFont* Font() const { return font_; }

  // The page of a tab's title, or the one shown last when no tab has it.
  void ShowPage(std::string_view title) {
    for (int page = 0; page < kPageCount; ++page) {
      if (kPages[page].title == title) {
        page_ = page;
      }
    }
  }

  void Open(std::function<void()> closed) {
    if (open_) {
      return;
    }
    open_ = true;
    releasing_ = false;
    closed_ = std::move(closed);
    listening_ = nullptr;
    held_ = PadButtons();  // what is held as it opens counts only once let go and pressed again
    input::SetPadsHeld(true);
    OpenPage(page_);
    replay::replayNoteSettingsScreen(true);
    platform::LogInfo("settings: the PC settings are open");
  }

  // Closed as the recording's screen closed (replay::replayNoteSettingsScreen): what the game's opener does next
  // (the pause ring closing itself) then happens at the same frame.
  void CloseForReplay() {
    if (open_) {
      Close();
    }
  }

  void Frame() {
    if (replay::replayPlaying()) {
      ReplayFrame();
      return;
    }
    if (input::KeyPressed(input::Key::kF11) && (open_ || !platform::guide::IsOpen())) {
      if (open_) {
        Close();
      } else {
        Open({});
        return;
      }
    }
    if (releasing_) {
      // The pads stay held after the screen closes until the button that closed it is let go, so the game never
      // takes it as a press of its own.
      if (PadButtons() == 0) {
        releasing_ = false;
        input::SetPadsHeld(false);
      }
      return;
    }
    if (!open_) {
      return;
    }
    if (kPages[page_].rebuilds) {
      Rebuild();
    }
    const Nav nav = ReadNav();
    Act(nav);
    if (open_) {
      settingsPreviewFrame(comparing_ ? FocusedName() : std::string_view());
      Draw();
    }
  }

 private:
  // A replay's frame. The screen opens where the game opens it and closes where the recording's closed, never from
  // its own reading of the input: it reads the keyboard through ImGui, whose events a replay does not have, and times
  // its repeats on the wall clock. Its changes come from the recording's events (replay::replayNoteSetting). A
  // recording made before the screen's events (replay::replaySettingsScreenNoted false) is closed by the recorded
  // keys that closed it: Escape, or F11, which also opens it.
  void ReplayFrame() {
    if (!replay::replaySettingsScreenNoted() && input::KeyPressed(input::Key::kF11)) {
      if (open_) {
        Close();
      } else {
        Open({});
        return;
      }
    }
    if (!replay::replaySettingsScreenNoted() && open_ && input::KeyPressed(input::Key::kEscape)) {
      Close();
    }
    if (releasing_) {
      if (PadButtons() == 0) {
        releasing_ = false;
        input::SetPadsHeld(false);
      }
      return;
    }
    if (open_) {
      interactive_ = false;
      Draw();
      interactive_ = true;
    }
  }

  void Close() {
    open_ = false;
    listening_ = nullptr;
    comparing_ = false;
    settingsPreviewFrame({});
    releasing_ = true;
    if (settingsUnsaved()) {
      settingsSave();
    }
    replay::replayNoteSettingsScreen(false);
    platform::LogInfo("settings: the PC settings are closed");
    if (closed_) {
      std::function<void()> closed = std::move(closed_);
      closed_ = {};
      closed();
    }
  }

  void OpenPage(int page) {
    page_ = page;
    comparing_ = false;
    rows_.clear();
    kPages[page].make(rows_);
    focus_ = 0;
    scroll_ = 0;
  }

  // The open page's rows made again, the focus and scroll kept where they can be.
  void Rebuild() {
    rows_.clear();
    kPages[page_].make(rows_);
    Focus(focus_);
  }

  void Focus(int row) {
    focus_ = std::clamp(row, 0, std::max(0, static_cast<int>(rows_.size()) - 1));
    scroll_ = std::clamp(scroll_, std::max(0, focus_ - kRowsShown + 1), focus_);
  }

  // The pad's presses this frame, held directions repeating; and the keyboard's through ImGui, which repeats its own.
  Nav ReadNav() {
    Nav nav;
    const double now = ImGui::GetTime();
    if (AnyKeyOrButtonDown()) {
      quietUntil_ = now + kKeyboardQuiet;
    }
    const uint16_t buttons = PadButtons();
    const uint16_t pressed = buttons & ~held_;
    held_ = buttons;
    if (now >= quietUntil_ && listening_ == nullptr) {
      const auto repeat = [&](uint16_t bit, size_t slot) {
        if ((pressed & bit) != 0) {
          repeatAt_[slot] = now + kRepeatDelay;
          return true;
        }
        if ((buttons & bit) != 0 && now >= repeatAt_[slot]) {
          repeatAt_[slot] = now + kRepeatInterval;
          return true;
        }
        return false;
      };
      nav.up = repeat(input::pad_button::kDpadUp, 0);
      nav.down = repeat(input::pad_button::kDpadDown, 1);
      nav.left = repeat(input::pad_button::kDpadLeft, 2);
      nav.right = repeat(input::pad_button::kDpadRight, 3);
      nav.accept = (pressed & input::pad_button::kA) != 0;
      nav.back = (pressed & input::pad_button::kB) != 0;
      nav.reset = (pressed & input::pad_button::kY) != 0;
      nav.prevPage = (pressed & input::pad_button::kLeftShoulder) != 0;
      nav.nextPage = (pressed & input::pad_button::kRightShoulder) != 0;
      nav.compare = (pressed & input::pad_button::kX) != 0;
    }
    if (listening_ == nullptr) {
      nav.up = nav.up || ImGui::IsKeyPressed(ImGuiKey_UpArrow);
      nav.down = nav.down || ImGui::IsKeyPressed(ImGuiKey_DownArrow);
      nav.left = nav.left || ImGui::IsKeyPressed(ImGuiKey_LeftArrow);
      nav.right = nav.right || ImGui::IsKeyPressed(ImGuiKey_RightArrow);
      nav.accept = nav.accept || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
      nav.back = nav.back || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
      nav.reset = nav.reset || ImGui::IsKeyPressed(ImGuiKey_Delete, false);
      nav.prevPage = nav.prevPage || ImGui::IsKeyPressed(ImGuiKey_Q, false) || ImGui::IsKeyPressed(ImGuiKey_PageUp, false);
      nav.nextPage = nav.nextPage || ImGui::IsKeyPressed(ImGuiKey_E, false) || ImGui::IsKeyPressed(ImGuiKey_PageDown, false);
      nav.compare = nav.compare || ImGui::IsKeyPressed(ImGuiKey_C, false);
    }
    return nav;
  }

  void Act(const Nav& nav) {
    if (listening_ != nullptr) {
      Listen();
      return;
    }
    if (nav.back) {
      Close();
      return;
    }
    if (nav.prevPage) {
      OpenPage((page_ + kPageCount - 1) % kPageCount);
    }
    if (nav.nextPage) {
      OpenPage((page_ + 1) % kPageCount);
    }
    if (rows_.empty()) {
      return;
    }
    const int count = static_cast<int>(rows_.size());
    if (nav.up) {
      Focus((focus_ + count - 1) % count);
    }
    if (nav.down) {
      Focus((focus_ + 1) % count);
    }
    Row& row = *rows_[static_cast<size_t>(focus_)];
    if (nav.left) {
      row.Step(-1);
    }
    if (nav.right) {
      row.Step(1);
    }
    if (nav.accept) {
      Accept(row);
    }
    if (nav.reset) {
      row.Reset();
    }
    if (nav.compare && (comparing_ || settingsPreviewHas(FocusedName()))) {
      comparing_ = !comparing_;
    }
  }

  // The focused row's setting's name, empty when it shows none.
  std::string_view FocusedName() const {
    const Setting* setting = rows_.empty() ? nullptr : rows_[static_cast<size_t>(focus_)]->Source();
    return setting != nullptr ? std::string_view(setting->name) : std::string_view();
  }

  // A steps a value on, or starts listening for a binding's key (from the next frame, so the press that started it is
  // not taken).
  void Accept(Row& row) {
    if (Setting* binding = row.Binding()) {
      listening_ = binding;
      listenFrom_ = ImGui::GetFrameCount() + 1;
      return;
    }
    if (!row.AcceptLabel().empty()) {
      row.Step(1);
    }
  }

  void Listen() {
    if (ImGui::GetFrameCount() < listenFrom_) {
      return;
    }
    if (input::KeyPressed(input::Key::kEscape)) {
      listening_ = nullptr;
      return;
    }
    const std::string_view control = std::string_view(listening_->name).substr(kKeysSection.size() + 1);
    const std::string chord = PressedChord(input::PadControlFromName(control).value_or(input::PadControl::kA));
    if (chord.empty()) {
      return;
    }
    settingsSet(listening_->name, chord);
    listening_ = nullptr;
    quietUntil_ = ImGui::GetTime() + kKeyboardQuiet;
  }

  ImVec2 RowMin(int shown) const { return ImVec2(kRowsMin.x, kRowsMin.y + float(shown) * (kRowHeight + kRowGap)); }

  void Draw() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImFont* font = font_ != nullptr ? font_ : ImGui::GetFont();
    Canvas canvas(*ImGui::GetBackgroundDrawList(), font, viewport->Pos, viewport->Size);
    if (comparing_) {
      settingsPreviewDrawBehind(canvas);
    }
    canvas.Dim();
    canvas.Pins(kBoardMin, kBoardMax);
    canvas.Board(kBoardMin, kBoardMax);
    canvas.Header(kHeaderMin, kHeaderMax, "PC Settings");
    canvas.Monitor(kMonitorMin, kMonitorMax, kMonitorRounding);
    DrawTabs(canvas);
    if (comparing_) {
      DrawComparison(canvas);
    } else {
      DrawRows(canvas);
      DrawHelp(canvas);
    }
    DrawPrompts(canvas);
    if (kPages[page_].beside != nullptr) {
      kPages[page_].beside(canvas);
    }
  }

  // The tabs across the monitor, each as wide as its title and an even share of the room the titles leave.
  void DrawTabs(Canvas& canvas) {
    float titles = 0.0f;
    for (const Page& page : kPages) {
      titles += canvas.TextWidth(kSmallSize, page.title);
    }
    const float padding = (kTabsMax.x - kTabsMin.x - titles) / kPageCount;
    float left = kTabsMin.x;
    for (int page = 0; page < kPageCount; ++page) {
      const ImVec2 min(left, kTabsMin.y);
      const ImVec2 max(left + canvas.TextWidth(kSmallSize, kPages[page].title) + padding, kTabsMax.y);
      left = max.x;
      const bool hovered = canvas.Hovered(min, max);
      if (interactive_ && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && page != page_) {
        OpenPage(page);
      }
      canvas.Tab(min, max, kPages[page].title, page == page_, hovered);
    }
  }

  void DrawRows(Canvas& canvas) {
    const ImVec2 pointer = canvas.Pointer();
    const bool moved = pointer.x != lastPointer_.x || pointer.y != lastPointer_.y;
    lastPointer_ = pointer;
    const ImVec2 listMax(kRowsMin.x + kRowsWidth, RowMin(kRowsShown).y - kRowGap);
    if (interactive_ && canvas.Hovered(kRowsMin, listMax) && ImGui::GetIO().MouseWheel != 0.0f && listening_ == nullptr) {
      const int most = std::max(0, static_cast<int>(rows_.size()) - kRowsShown);
      scroll_ = std::clamp(scroll_ - static_cast<int>(ImGui::GetIO().MouseWheel), 0, most);
      focus_ = std::clamp(focus_, scroll_, scroll_ + kRowsShown - 1);
    }
    for (int shown = 0; shown < kRowsShown; ++shown) {
      const int index = scroll_ + shown;
      if (index >= static_cast<int>(rows_.size())) {
        break;
      }
      DrawRow(canvas, index, shown, moved);
    }
  }

  // Row `index` in the list's place `shown`; the pointer over it focuses it when it `moved`, and a click changes it.
  void DrawRow(Canvas& canvas, int index, int shown, bool moved) {
    Row& row = *rows_[static_cast<size_t>(index)];
    const ImVec2 min = RowMin(shown);
    const ImVec2 max(min.x + kRowsWidth, min.y + kRowHeight);
    const ImVec2 cellMin(min.x + kCellInset, min.y);
    const ImVec2 valueMin(max.x - kValueInset - kValueWidth, min.y + (kRowHeight - kValueHeight) * 0.5f);
    const ImVec2 valueMax(max.x - kValueInset, valueMin.y + kValueHeight);
    if (interactive_ && listening_ == nullptr && canvas.Hovered(min, max)) {
      if (moved || ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        focus_ = index;
      }
      if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const bool back = canvas.Hovered(valueMin, ImVec2(valueMin.x + kValueWidth * 0.5f, valueMax.y));
        if (row.Binding() != nullptr || row.LabelWidth() > 0.0f) {
          Accept(row);
        } else {
          row.Step(back ? -1 : 1);
        }
      }
    }
    const bool focused = index == focus_;
    const bool listening = listening_ != nullptr && listening_ == row.Binding();
    canvas.Cell(cellMin, max, focused, !row.Changeable());
    const float labelEnd = row.LabelWidth() > 0.0f ? cellMin.x + kLabelInset + row.LabelWidth() : valueMin.x - 8.0f;
    canvas.TextIn(ImVec2(cellMin.x + kLabelInset, min.y), ImVec2(labelEnd, max.y), kTextSize, focused ? colours::kTextWhite : colours::kInk, row.Label(), Align::kLeft, focused, 0.0f);
    if (!row.DrawsValue(canvas, ImVec2(labelEnd, valueMin.y), valueMax, focused)) {
      canvas.Lcd(valueMin, valueMax, listening ? "Press a key" : row.Value(), focused && row.Changeable() && row.Binding() == nullptr);
    }
  }

  // The comparison of the focused option (settings_preview.h): its row on the monitor's top line, left and right still
  // changing it, and its two pictures filling the rest of the monitor.
  void DrawComparison(Canvas& canvas) {
    if (rows_.empty()) {
      return;
    }
    DrawRow(canvas, focus_, 0, false);
    const ImVec2 top = RowMin(1);
    settingsPreviewDraw(canvas, ImVec2(kMonitorMin.x + kComparisonInset, top.y - kRowGap), ImVec2(kMonitorMax.x - kComparisonInset, kMonitorMax.y - kComparisonInset));
  }

  void DrawHelp(Canvas& canvas) {
    canvas.Paper(kHelpMin, kHelpMax);
    std::string help;
    if (listening_ != nullptr) {
      help = std::format("Press the key or mouse button for {}, with Shift, Ctrl or Alt held for a chord. Escape keeps it as it is.", listening_->label);
    } else if (!rows_.empty()) {
      help = rows_[static_cast<size_t>(focus_)]->Help();
    }
    canvas.WrappedIn(ImVec2(kHelpMin.x + kHelpInsetX, kHelpMin.y + kHelpInsetY), ImVec2(kHelpMax.x - kHelpInsetX, kHelpMax.y - kHelpInsetY), kSmallSize, colours::kInk, help, Align::kLeft);
  }

  void DrawPrompts(Canvas& canvas) {
    Row* row = rows_.empty() ? nullptr : rows_[static_cast<size_t>(focus_)].get();
    const bool keys = row != nullptr && row->Binding() != nullptr;
    const std::string_view accept = keys ? "Set Key" : row != nullptr ? row->AcceptLabel() : "Change";
    const std::string_view compare = comparing_ ? "Close Comparison" : settingsPreviewHas(FocusedName()) ? "Compare" : "";
    const std::array<std::pair<std::string_view, std::string_view>, 5> prompts = {{{"A", accept}, {"X", compare}, {"Y", "Default"}, {"LB RB", "Pages"}, {"B", "Back"}}};
    float width = 0.0f;
    for (const auto& [buttons, label] : prompts) {
      if (!label.empty()) {
        width += canvas.PromptWidth(buttons, label);
      }
    }
    float x = (Canvas::kScreen.x - (width - Canvas::kPromptGap)) * 0.5f;
    for (const auto& [buttons, label] : prompts) {
      if (!label.empty()) {
        x += canvas.Prompt(ImVec2(x, kPromptsTop), buttons, label);
      }
    }
  }

  ImFont* font_ = nullptr;
  bool open_ = false;
  bool releasing_ = false;
  bool interactive_ = true;  // the pointer focuses and clicks change; off while a replay draws the screen
  bool comparing_ = false;   // the focused graphics option's comparison shown in place of the rows (X)
  std::function<void()> closed_;
  int page_ = 0;
  int focus_ = 0;
  int scroll_ = 0;
  std::vector<std::unique_ptr<Row>> rows_;
  Setting* listening_ = nullptr;
  int listenFrom_ = 0;
  uint16_t held_ = 0;
  std::array<double, 4> repeatAt_{};
  double quietUntil_ = 0.0;
  ImVec2 lastPointer_{-1.0f, -1.0f};
};

Screen& TheScreen() {
  static Screen screen;
  return screen;
}

}  // namespace

void settingsScreenInit() {
  TheScreen().Init();
}

void settingsScreenFrame() {
  TheScreen().Frame();
  settingsRefsFrame();  // a route's capture of the comparison's reference pictures (settings_refs.h), if one is queued
}

void settingsScreenOpen(std::function<void()> closed) {
  TheScreen().Open(std::move(closed));
}

void settingsScreenOpenPage(std::string_view title, std::function<void()> closed) {
  Screen& screen = TheScreen();
  if (screen.IsOpen()) {
    return;
  }
  screen.ShowPage(title);
  screen.Open(std::move(closed));
}

bool settingsScreenIsOpen() {
  return TheScreen().IsOpen();
}

void settingsScreenCloseForReplay() {
  TheScreen().CloseForReplay();
}

ImFont* settingsScreenFont() {
  return TheScreen().Font();
}

}  // namespace detip::native::settings

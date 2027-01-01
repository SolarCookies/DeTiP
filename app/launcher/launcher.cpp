#include "app/launcher/launcher.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

#include <imgui.h>
#include <stb_image.h>

#include "app/launcher/launcher_install.h"
#include "app/launcher/launcher_options.h"
#include "app/launcher/launcher_presets.h"
#include "app/launcher/launcher_saves.h"
#include "app/launcher/launcher_style.h"
#include "app/launcher/launcher_window.h"
#include "game/settings/settings.h"
#include "platform/platform.h"

namespace detip::native::app::launcher {

namespace {

// What --launcher takes besides on and off (app_options.cpp).
constexpr std::string_view kShots = "shots=";
constexpr std::string_view kInstall = "install=";
constexpr const char* kDiscordUrl = "https://discord.gg/39AtUkYr7s";
constexpr const char* kKofiUrl = "https://ko-fi.com/solarcookies";

// How far down the wallpaper the window's top is, as a share of what does not fit: the pinatas' heads and the title show.
constexpr float kWallpaperTop = 0.54f;

// The bar along the bottom, with the buttons.
constexpr float kBarHeight = 100.0f;

enum class Page { kMain, kOptions, kInstall, kPresets, kSaves };

class Launcher {
 public:
  bool Open(const ProgramOptions& options);
  void Close() { window_.Close(); }
  Outcome Loop();
  // An install begun without a click (--launcher install=<source>).
  void Install(const std::filesystem::path& source);
  // Every page once into a PNG file of the folder, for looking at them without a window (--launcher shots=<folder>).
  void TakeShots(const std::filesystem::path& folder);

 private:
  void Draw();
  void DrawWallpaper();
  void DrawBar();
  void DrawLinks();
  // On the main page, that uninstalling the app deletes the saves, with a button to the page about it.
  void DrawSavesWarning();
  void Play();
  // To the main page, by way of the one about the saves and the machine's presets when they are due.
  void GoToMain();

  LauncherWindow window_;
  ImTextureID wallpaper_ = ImTextureID_Invalid;
  ImVec2 wallpaper_size_;
  Page page_ = Page::kMain;
  OptionsPage options_page_;
  InstallPage install_page_;
  PresetsPage presets_page_;
  SavesPage saves_page_;
  GameInstall install_;
  bool is_installed_ = false;
  bool plays_ = false;
  bool is_hidden_ = false;  // nobody can click: the loop ends by itself once an install has
};

bool Launcher::Open(const ProgramOptions& options) {
  LauncherWindow::Options window;
  window.driver = render::rhi::ParseDriver(options.renderDriver).value_or(render::rhi::Driver::kAuto);
  window.validation = options.render.validation;
  window.hidden = options.render.hidden || options.launcher.starts_with(kShots);
  is_hidden_ = window.hidden;
  if (!window_.Open(window)) {
    return false;
  }
  const std::filesystem::path folder = platform::ShippedFolder() / "data" / "launcher";
  style::Init(folder);
  std::vector<uint8_t> file;
  int width = 0, height = 0, channels = 0;
  if (platform::ReadWholeFile(folder / "wallpaper.jpg", file)) {
    if (stbi_uc* const pixels = stbi_load_from_memory(file.data(), int(file.size()), &width, &height, &channels, 4)) {
      wallpaper_ = render::overlay::CreateImage(uint32_t(width), uint32_t(height), pixels);
      wallpaper_size_ = {float(width), float(height)};
      stbi_image_free(pixels);
    }
  }
  GoToMain();
  return true;
}

void Launcher::GoToMain() {
  is_installed_ = GameInstall::IsInstalled();
  page_ = SavesPage::IsDue() ? Page::kSaves : is_installed_ && PresetsPage::IsDue() ? Page::kPresets : Page::kMain;
}

void Launcher::Play() {
  if (settings::settingsUnsaved()) {
    settings::settingsSave();
  }
  plays_ = true;
}

void Launcher::DrawWallpaper() {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImDrawList* const list = ImGui::GetWindowDrawList();
  if (wallpaper_ != ImTextureID_Invalid) {
    // The picture fills the window, what does not fit cut off.
    const float scale = std::max(display.x / wallpaper_size_.x, display.y / wallpaper_size_.y);
    const float shown_x = display.x / (wallpaper_size_.x * scale);
    const float shown_y = display.y / (wallpaper_size_.y * scale);
    const ImVec2 from = {(1.0f - shown_x) * 0.5f, (1.0f - shown_y) * kWallpaperTop};
    list->AddImage(wallpaper_, {0.0f, 0.0f}, display, from, {from.x + shown_x, from.y + shown_y});
  }
  list->AddRectFilled({0.0f, display.y - style::Px(kBarHeight)}, display, style::kBar);
  if (page_ != Page::kMain) {
    list->AddRectFilled({0.0f, 0.0f}, display, IM_COL32(0, 0, 0, 120));
  }
}

void Launcher::DrawLinks() {
#if defined(__SWITCH__)
  return;  // the console has no browser to open them in
#endif
  const ImVec2 size = {style::Px(110.0f), style::Px(34.0f)};
  ImGui::SetCursorPos({ImGui::GetIO().DisplaySize.x - (size.x + style::Px(10.0f)) * 2.0f - style::Px(14.0f), style::Px(24.0f)});
  if (style::Button("Discord", style::kBlue, size)) {
    platform::OpenUrl(kDiscordUrl);
  }
  ImGui::SameLine();
  if (style::Button("Ko-fi", style::kBlue, size)) {
    platform::OpenUrl(kKofiUrl);
  }
}

void Launcher::DrawSavesWarning() {
  const ImVec2 margin = {style::Px(28.0f), style::Px(24.0f)};
  const ImVec2 padding = {style::Px(16.0f), style::Px(10.0f)};
  const ImVec2 button = {style::Px(130.0f), style::Px(34.0f)};
  const char* const text = "Uninstalling DeTiP deletes your saves.";
  const ImVec2 text_size = ImGui::CalcTextSize(text);
  const float width = text_size.x + button.x + padding.x * 3.0f;
  ImGui::GetWindowDrawList()->AddRectFilled(margin, {margin.x + width, margin.y + button.y + padding.y * 2.0f}, style::kPanel, style::Px(6.0f));
  ImGui::SetCursorPos({margin.x + padding.x, margin.y + padding.y + (button.y - text_size.y) * 0.5f});
  ImGui::PushStyleColor(ImGuiCol_Text, style::kTextBad);
  ImGui::TextUnformatted(text);
  ImGui::PopStyleColor();
  ImGui::SetCursorPos({margin.x + width - padding.x - button.x, margin.y + padding.y});
  if (style::Button("Keep Them", style::kOrange, button)) {
    page_ = Page::kSaves;
  }
}

void Launcher::DrawBar() {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const float height = style::Px(kBarHeight);
  const float top = display.y - height;
  const float margin = style::Px(28.0f);

  ImGui::SetCursorPos({margin, top + style::Px(18.0f)});
  ImGui::BeginGroup();
  style::PushBoldText(style::kHeadingText);
  ImGui::TextUnformatted("DeTiP");
  style::PopText();
  style::PushText(style::kSmallText);
  ImGui::PushStyleColor(ImGuiCol_Text, style::kTextDim);
  ImGui::TextUnformatted(is_installed_ ? "Version " DETIP_VERSION : "Version " DETIP_VERSION ". The game's files are not installed yet.");
  ImGui::PopStyleColor();
  style::PopText();
  ImGui::EndGroup();

  // The buttons from the right: the one to press large, the others beside it.
  const ImVec2 large = {style::Px(230.0f), style::Px(64.0f)};
  const ImVec2 small = {style::Px(150.0f), style::Px(46.0f)};
  float right = display.x - margin - large.x;
  ImGui::SetCursorPos({right, top + (height - large.y) * 0.5f});
  style::PushBoldText(style::kButtonText);
  if (style::MainButton(is_installed_ ? "PLAY" : "INSTALL", is_installed_ ? style::kGreen : style::kOrange, large)) {
    if (is_installed_) {
      Play();
    } else {
      page_ = Page::kInstall;
    }
  }
  style::PopText();
  right -= small.x + style::Px(14.0f);
  ImGui::SetCursorPos({right, top + (height - small.y) * 0.5f});
  if (style::Button("Options", style::kGrey, small)) {
    page_ = Page::kOptions;
  }
  if (!is_installed_) {
    return;
  }
  right -= small.x + style::Px(14.0f);
  ImGui::SetCursorPos({right, top + (height - small.y) * 0.5f});
  if (style::Button("Game Files", style::kGrey, small)) {
    page_ = Page::kInstall;
  }
  bool shows = settings::settingsBool(settings::kLauncher);
  const char* const label = "Show this at the start";
  right -= ImGui::CalcTextSize(label).x + ImGui::GetFrameHeight() + style::Px(34.0f);
  ImGui::SetCursorPos({right, top + (height - ImGui::GetFrameHeight()) * 0.5f});
  if (ImGui::Checkbox(label, &shows)) {
    settings::settingsSet(settings::kLauncher, shows ? "true" : "false");
  }
}

void Launcher::Draw() {
  style::BeginFrame();
  install_.Update();
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  const ImGuiWindowFlags inputs = page_ == Page::kMain ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoInputs;
  ImGui::Begin("launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings | inputs);
  DrawWallpaper();
  if (page_ == Page::kMain) {
    DrawBar();
    DrawLinks();
    if (SavesPage::HasWarning()) {
      DrawSavesWarning();
    }
  }
  ImGui::End();
  ImGui::PopStyleVar();
  switch (page_) {
    case Page::kMain:
      break;
    case Page::kOptions:
      if (const OptionsPage::Leaves leaves = options_page_.Draw(); leaves != OptionsPage::Leaves::kNot) {
        page_ = leaves == OptionsPage::Leaves::kToPresets ? Page::kPresets : Page::kMain;
      }
      break;
    case Page::kInstall:
      if (install_page_.Draw(window_, install_)) {
        GoToMain();
      }
      break;
    case Page::kPresets:
      if (presets_page_.Draw()) {
        page_ = Page::kMain;
      }
      break;
    case Page::kSaves:
      if (saves_page_.Draw()) {
        GoToMain();
      }
      break;
  }
}

Outcome Launcher::Loop() {
  while (window_.BeginFrame()) {
    Draw();
    window_.EndFrame();
    if (is_hidden_ && install_.state() != GameInstall::State::kRunning) {
      return GameInstall::IsInstalled() ? Outcome::kPlay : Outcome::kQuit;
    }
    if (plays_) {
      return Outcome::kPlay;
    }
  }
  install_.Stop();
  if (settings::settingsUnsaved()) {
    settings::settingsSave();
  }
  return Outcome::kQuit;
}

void Launcher::Install(const std::filesystem::path& source) {
  page_ = Page::kInstall;
  install_.Start(source);
}

void Launcher::TakeShots(const std::filesystem::path& folder) {
  // Dear ImGui lays a window out in its first frames, so each page is drawn a few times before its picture.
  constexpr int kFrames = 4;
  const auto shoot = [&](Page page, const std::string& name) {
    page_ = page;
    for (int frame = 0; frame < kFrames && window_.BeginFrame(); ++frame) {
      Draw();
      if (frame + 1 < kFrames) {
        window_.EndFrame();
      } else {
        window_.EndFrameInto(folder / (name + ".png"));
      }
    }
  };
  shoot(Page::kMain, "main");
  for (size_t group = 0; group < OptionsPage::GroupCount(); ++group) {
    options_page_.ShowGroup(group);
    shoot(Page::kOptions, std::format("options_{}", group));
  }
  shoot(Page::kInstall, "install");
  if (PresetsPage::HasPresets()) {
    shoot(Page::kPresets, "presets");
  }
  if (SavesPage::HasWarning()) {
    shoot(Page::kSaves, "saves");
    saves_page_.ShowRefused();
    shoot(Page::kSaves, "saves_refused");
  }
}

}  // namespace

bool IsWanted(const ProgramOptions& options) {
  if (options.launcher == "off") {
    return false;
  }
  if (!options.launcher.empty()) {
    return true;
  }
  const replay::replayOptions_s& replay = options.replay;
  const bool is_replay = !replay.replay.empty() || !replay.compare.empty() || !replay.continuation.empty();
  const bool is_test = options.render.hidden || !options.input.empty() || !options.screenshots.empty() || options.quitSeconds != 0 || options.crashTestSeconds != 0;
  return !is_replay && !is_test && (settings::settingsBool(settings::kLauncher) || !GameInstall::IsInstalled() || SavesPage::IsDue());
}

Outcome Run(const ProgramOptions& options) {
  Launcher launcher;
  if (!launcher.Open(options)) {
    platform::LogWarn("launcher: passed over, as its window could not be made");
    return Outcome::kPlay;
  }
  Outcome outcome = Outcome::kQuit;
  if (options.launcher.starts_with(kShots)) {
    launcher.TakeShots(std::filesystem::path(options.launcher.substr(kShots.size())));
  } else {
    if (options.launcher.starts_with(kInstall)) {
      launcher.Install(std::filesystem::path(options.launcher.substr(kInstall.size())));
    }
    outcome = launcher.Loop();
  }
  launcher.Close();
  platform::LogInfo("launcher: closed, {}", outcome == Outcome::kPlay ? "the game starts" : "the program ends");
  return outcome;
}

}  // namespace detip::native::app::launcher

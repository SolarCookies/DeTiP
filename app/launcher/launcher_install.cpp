#include "app/launcher/launcher_install.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include <imgui.h>

#include "app/launcher/launcher_style.h"
#include "app/launcher/launcher_window.h"
#include "platform/platform.h"
#include "platform/platform_dialog.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::app::launcher {

namespace {

// The installer's lines (install/progress.h, install/main.cpp).
constexpr std::string_view kProgressLine = "@progress ";
constexpr std::string_view kFinishedLine = "@finished ";
constexpr std::string_view kErrorLine = "detip_install: ";

constexpr double kGigabyte = 1024.0 * 1024.0 * 1024.0;
// How often the folders are looked through again for a copy of the game that has been put there.
constexpr std::chrono::seconds kLookInterval{2};

std::string Utf8(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return {text.begin(), text.end()};
}

std::filesystem::path PathOf(std::string_view text) {
  // A path copied from a file manager comes in quotes.
  if (text.size() >= 2 && text.front() == '"' && text.back() == '"') {
    text = text.substr(1, text.size() - 2);
  }
  return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// The free space where the files go, none when the system does not say. The folder itself may not be there yet.
std::optional<double> FreeGigabytes() {
  std::filesystem::path folder = GameInstall::Folder();
  while (!platform::Exists(folder) && folder.has_relative_path()) {
    folder = folder.parent_path();
  }
  std::error_code error;
  const std::filesystem::space_info space = std::filesystem::space(folder, error);
  return error ? std::nullopt : std::optional<double>(double(space.available) / kGigabyte);
}

}  // namespace

bool GameInstall::IsInstalled() {
  return platform::Exists(platform::ContentRoot() / "index.csv");  // the installer writes it last
}

std::filesystem::path GameInstall::Folder() {
  return platform::ContentRoot();
}

void GameInstall::Start(const std::filesystem::path& source) {
  state_ = State::kRunning;
  percent_ = 0;
  doing_ = "Starting";
  message_.clear();
  error_.clear();
  finished_ = -1;
  started_ = std::chrono::steady_clock::now();
  if (Folder().filename() != "content") {
    Fail("The installer makes a folder named content, and this run was told to use " + Utf8(Folder()) + ".");
    return;
  }
  platform::LogInfo("launcher: installing from {} into {}", Utf8(source), Utf8(Folder()));
  if (std::string why; !run_.Start(source, Folder().parent_path(), &why)) {
    Fail(std::move(why));
  }
}

void GameInstall::Stop() {
  if (state_ != State::kRunning) {
    return;
  }
  run_.Stop();
  platform::LogInfo("launcher: the install was stopped at {}%", percent_);
  state_ = State::kIdle;
}

void GameInstall::Dismiss() {
  if (state_ != State::kRunning) {
    state_ = State::kIdle;
  }
}

std::chrono::seconds GameInstall::elapsed() const {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started_);
}

void GameInstall::Fail(std::string message) {
  state_ = State::kFailed;
  message_ = std::move(message);
  platform::LogError("launcher: the install failed: {}", message_);
}

void GameInstall::TakeLine(const std::string& line) {
  if (line.starts_with(kProgressLine)) {
    char* rest = nullptr;
    percent_ = int(std::strtol(line.c_str() + kProgressLine.size(), &rest, 10));
    const std::string doing = *rest == ' ' ? rest + 1 : rest;
    if (doing != doing_) {
      doing_ = doing;
      platform::LogInfo("launcher: {}%, {}", percent_, doing_);
    }
    return;
  }
  if (line.starts_with(kFinishedLine)) {
    finished_ = std::atoi(line.c_str() + kFinishedLine.size());
    return;
  }
  if (line.starts_with(kErrorLine)) {
    error_ = line.substr(kErrorLine.size());
  }
  platform::LogInfo("installer: {}", line);
}

void GameInstall::Update() {
  if (state_ != State::kRunning) {
    return;
  }
  const bool is_running = run_.IsRunning();  // before its lines, so that the last ones are not missed
  for (const std::string& line : run_.TakeLines()) {
    TakeLine(line);
  }
  if (is_running) {
    return;
  }
  run_.Stop();
  if (finished_ == 0 && IsInstalled()) {
    state_ = State::kDone;
  } else if (finished_ == 2 && IsInstalled()) {
    state_ = State::kDoneWithProblems;
  } else {
    Fail(error_.empty() ? "The installer ended before it was done. The game's log says how far it came." : error_);
  }
}

bool InstallPage::Draw(const LauncherWindow& window, GameInstall& install) {
  if (const std::optional<std::filesystem::path> chosen = platform::TakeChosenPath()) {
    const std::string text = Utf8(*chosen);
    std::snprintf(source_, sizeof(source_), "%s", text.c_str());
  }
  style::BeginPanel("Install the Game's Files", {style::Px(860.0f), style::Px(430.0f)});
  if (install.state() == GameInstall::State::kIdle || install.state() == GameInstall::State::kFailed) {
    DrawSource(window, install);
  } else {
    DrawRun(install);
  }
  const bool is_new = install.state() == GameInstall::State::kDone || install.state() == GameInstall::State::kDoneWithProblems;
  const bool leaves = install.state() != GameInstall::State::kRunning && [is_new] {
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - style::Px(24.0f + 44.0f));
    const ImVec2 size = {style::Px(140.0f), style::Px(44.0f)};
    return (is_new ? style::MainButton("Continue", style::kGreen, size) : style::Button("Back", style::kGrey, size)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
  }();
  style::EndPanel();
  if (leaves) {
    install.Dismiss();
  }
  return leaves;
}

// The copies of the game that lie where they are looked for, one of them chosen.
void InstallPage::DrawFound() {
  if (const auto now = std::chrono::steady_clock::now(); now - looked_ >= kLookInterval) {
    looked_ = now;
    found_ = FindSources();
    if (source_[0] == '\0' && !found_.empty()) {
      std::snprintf(source_, sizeof(source_), "%s", Utf8(found_.front().path).c_str());
    }
  }
  for (const FoundSource& source : found_) {
    const std::string path = Utf8(source.path);
    if (ImGui::RadioButton(source.name.c_str(), path == source_)) {
      std::snprintf(source_, sizeof(source_), "%s", path.c_str());
    }
  }
  if (found_.empty()) {
    ImGui::TextUnformatted(std::format("To use one from a computer, copy it into {}. It then shows here.", platform::PlayerFolderInWords()).c_str());
  }
}

void InstallPage::DrawSource(const LauncherWindow& window, GameInstall& install) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted("DeTiP plays with the files of your own copy of Viva Pi\u00f1ata: Trouble in Paradise for the Xbox 360. Choose its disc image, an .iso file, or the folder it was extracted to, the one with default.xex in it.");
  ImGui::Spacing();
  if (platform::IsWithoutDesktop()) {
    DrawFound();
  } else {
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##source", "The disc image or folder", source_, sizeof(source_));
  }
  if (platform::HasFileDialog()) {
    if (style::Button("Choose a Disc Image...", style::kBlue, {style::Px(240.0f), style::Px(40.0f)})) {
      platform::ShowFileDialog(window.window(), "Xbox 360 disc image", "iso");
    }
    ImGui::SameLine();
  }
  if (platform::HasFolderDialog()) {
    if (style::Button("Choose a Folder...", style::kBlue, {style::Px(200.0f), style::Px(40.0f)})) {
      platform::ShowFolderDialog(window.window());
    }
  }
  ImGui::NewLine();
  const std::optional<double> free = FreeGigabytes();
  const bool is_short = free && *free < InstallerRun::kGigabytes && !GameInstall::IsInstalled();
  ImGui::PushStyleColor(ImGuiCol_Text, is_short ? style::kTextBad : style::kTextDim);
  style::PushText(style::kSmallText);
  const std::string_view time = platform::IsWithoutDesktop() ? "It takes a while, so plug in the charger." : "It takes a few minutes, longer from a slow disk.";
  const std::string room = free ? std::format(" There is {:.1f} GB free.", *free) : std::string();
  ImGui::TextUnformatted(std::format("They take {:.1f} GB in {}.{} {} Files that are installed already are kept.", InstallerRun::kGigabytes, Utf8(GameInstall::Folder()), room, time).c_str());
  style::PopText();
  ImGui::PopStyleColor();
  if (install.state() == GameInstall::State::kFailed) {
    ImGui::PushStyleColor(ImGuiCol_Text, style::kTextBad);
    ImGui::TextUnformatted(("The install failed: " + install.message()).c_str());
    ImGui::PopStyleColor();
  }
  ImGui::PopTextWrapPos();
  const ImVec2 size = {style::Px(200.0f), style::Px(44.0f)};
  ImGui::SetCursorPos({ImGui::GetWindowWidth() - style::Px(28.0f) - size.x, ImGui::GetWindowHeight() - style::Px(24.0f) - size.y});
  if (style::MainButton("Install", style::kGreen, size, source_[0] != '\0')) {
    install.Start(PathOf(source_));
  }
}

void InstallPage::DrawRun(GameInstall& install) {
  const bool is_running = install.state() == GameInstall::State::kRunning;
  ImGui::PushTextWrapPos(0.0f);
  if (is_running) {
    ImGui::TextUnformatted(platform::IsWithoutDesktop() ? "The files are being converted for this version. Keep DeTiP open until it is done. Should it be closed, the next install goes on from there." : "The files are being converted for this version. You can go on using your computer.");
    ImGui::Dummy({0.0f, style::Px(30.0f)});
    ImGui::TextUnformatted(install.doing().c_str());
    ImGui::ProgressBar(float(install.percent()) / 100.0f, {-1.0f, style::Px(34.0f)});
    ImGui::PushStyleColor(ImGuiCol_Text, style::kTextDim);
    ImGui::TextUnformatted(std::format("{:%M:%S}", install.elapsed()).c_str());
    ImGui::PopStyleColor();
  } else if (install.state() == GameInstall::State::kDone) {
    ImGui::TextUnformatted("The game's files are installed. Have fun in the garden!");
  } else {
    ImGui::TextUnformatted("The game's files are installed, but some of them could not be converted. The game may miss a few things. install.log in the folder of the files lists them.");
    ImGui::Spacing();
    if (!platform::IsWithoutDesktop() && style::Button("Show the Folder", style::kBlue, {style::Px(200.0f), style::Px(40.0f)})) {
      platform::ShowFolder(GameInstall::Folder());
    }
  }
  ImGui::PopTextWrapPos();
  if (is_running) {
    const ImVec2 size = {style::Px(140.0f), style::Px(44.0f)};
    ImGui::SetCursorPos({ImGui::GetWindowWidth() - style::Px(28.0f) - size.x, ImGui::GetWindowHeight() - style::Px(24.0f) - size.y});
    if (style::Button("Stop", style::kGrey, size)) {
      install.Stop();
    }
  }
}

}  // namespace detip::native::app::launcher

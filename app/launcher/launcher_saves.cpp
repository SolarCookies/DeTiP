#include "app/launcher/launcher_saves.h"

#include <filesystem>
#include <format>

#include <imgui.h>

#include "app/launcher/launcher_style.h"
#include "game/settings/settings.h"
#include "platform/platform.h"

namespace detip::native::app::launcher {

namespace {

constexpr std::chrono::milliseconds kLookInterval{500};

void SetAsked(bool asked) {
  settings::settingsSet(settings::kSavesAsked, asked ? "true" : "false");
  if (settings::settingsUnsaved()) {
    settings::settingsSave();
  }
}

}  // namespace

bool SavesPage::HasWarning() {
  return platform::WhereSavesAre() != platform::SavesPlace::kKept;
}

bool SavesPage::IsDue() {
  if (HasWarning()) {
    return !settings::settingsBool(settings::kSavesAsked);
  }
  // Asked again should the player take the permission back, as the saves would seem to be gone.
  if (settings::settingsBool(settings::kSavesAsked)) {
    SetAsked(false);
  }
  return false;
}

bool SavesPage::IsKept() {
  const auto now = std::chrono::steady_clock::now();
  if (now - looked_ < kLookInterval) {
    return false;
  }
  looked_ = now;
  std::filesystem::path aside;
  if (platform::KeepSaves(&aside) != platform::SavesPlace::kKept) {
    return false;
  }
  if (!aside.empty()) {
    platform::ShowMessage(platform::MessageKind::kInformation, "Saves from Before", std::format("There were saves in games/DeTiP from an earlier install, and the game uses those. The ones made since are kept beside them, in {}.", aside.filename().string()), {"OK"}, nullptr);
  }
  return true;
}

void SavesPage::Leave() {
  SetAsked(HasWarning());
  is_refused_ = false;
}

bool SavesPage::Draw() {
  if (IsKept()) {
    Leave();
    return true;
  }
  style::BeginPanel(is_refused_ ? "Your Saves Are Not Safe" : "Keep Your Saves", {style::Px(860.0f), style::Px(320.0f)});
  ImGui::PushTextWrapPos(0.0f);
  if (platform::WhereSavesAre() == platform::SavesPlace::kNotMoved) {
    ImGui::PushStyleColor(ImGuiCol_Text, style::kTextBad);
    ImGui::TextUnformatted("The saves could not be copied to games/DeTiP, so they are still in the app's own folder. Uninstalling DeTiP deletes them. See whether the phone has room left.");
    ImGui::PopStyleColor();
  } else if (is_refused_) {
    ImGui::PushStyleColor(ImGuiCol_Text, style::kTextBad);
    ImGui::TextUnformatted("DeTiP may not use the phone's storage, so your saves go in the app's own folder. Uninstalling DeTiP deletes them.");
    ImGui::PopStyleColor();
    ImGui::Spacing();
    ImGui::TextUnformatted("You can still allow it, now or later in the phone's settings. The saves are then moved to games/DeTiP the next time DeTiP starts.");
  } else {
    ImGui::TextUnformatted("Android deletes an app's own folder when the app is uninstalled. Allow DeTiP to use the phone's storage and your saves go in the folder games/DeTiP instead, where they stay.");
    ImGui::Spacing();
    ImGui::TextUnformatted("Press Allow, turn on the switch for DeTiP on the page that opens, then come back.");
  }
  ImGui::PopTextWrapPos();

  const ImVec2 size = {style::Px(200.0f), style::Px(44.0f)};
  const float margin = style::Px(28.0f);
  const float top = ImGui::GetWindowHeight() - style::Px(24.0f) - size.y;
  ImGui::SetCursorPos({margin, top});
  const bool refuses = style::Button(is_refused_ ? "Continue Without" : "Not Now", style::kGrey, size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
  ImGui::SetCursorPos({ImGui::GetWindowWidth() - margin - size.x, top});
  const bool allows = style::MainButton("Allow", style::kGreen, size);
  style::EndPanel();

  const bool leaves = refuses && is_refused_;
  if (allows) {
    platform::AskToKeepSaves();
  }
  // Until the player is back with the permission it counts as refused, so that coming back without it shows the warning.
  is_refused_ |= refuses || allows;
  if (leaves) {
    Leave();
  }
  return leaves;
}

}  // namespace detip::native::app::launcher

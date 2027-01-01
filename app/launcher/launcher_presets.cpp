#include "app/launcher/launcher_presets.h"

#include <string>

#include <imgui.h>

#include "app/launcher/launcher_style.h"
#include "game/settings/settings.h"
#include "game/settings/settings_devices.h"

namespace detip::native::app::launcher {

namespace {

// One preset as a card with its name, what it does and its button; true when the button was pressed.
bool DrawCard(const settings::DevicePreset& preset, ImVec2 size) {
  const std::string name(preset.name);
  const std::string about(preset.about);
  const float margin = style::Px(20.0f);
  ImGui::PushStyleColor(ImGuiCol_ChildBg, style::kBar);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(margin, margin));
  ImGui::BeginChild(name.c_str(), size, ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened);
  style::PushBoldText(style::kButtonText);
  ImGui::TextUnformatted(name.c_str());
  style::PopText();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(about.c_str());
  ImGui::PopTextWrapPos();
  const ImVec2 button = {size.x - margin * 2.0f, style::Px(46.0f)};
  ImGui::SetCursorPos({margin, size.y - margin - button.y});
  const bool chosen = style::Button(settings::settingsHasPreset(preset) ? "Keep This One" : "Use This One", style::kGreen, button);
  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  return chosen;
}

}  // namespace

bool PresetsPage::HasPresets() {
  const settings::DeviceSettings* const device = settings::settingsDevice();
  return device != nullptr && !device->presets.empty();
}

bool PresetsPage::IsDue() {
  return HasPresets() && !settings::settingsBool(settings::kPresetsOffered);
}

bool PresetsPage::Draw() {
  const settings::DeviceSettings* const device = settings::settingsDevice();
  if (device == nullptr) {
    return true;
  }
  const std::string heading = "Graphics Presets for " + std::string(device->name);
  style::BeginPanel(heading.c_str(), {style::Px(860.0f), style::Px(430.0f)});
  ImGui::PushStyleColor(ImGuiCol_Text, style::kTextDim);
  ImGui::TextUnformatted("Settings that suit this machine. All of them can be changed under Options.");
  ImGui::PopStyleColor();
  ImGui::Spacing();
  bool leaves = false;
  const float gap = style::Px(20.0f);
  const float count = float(device->presets.size());
  const ImVec2 card = {(ImGui::GetContentRegionAvail().x - gap * (count - 1.0f)) / count, style::Px(220.0f)};
  for (const settings::DevicePreset& preset : device->presets) {
    if (&preset != &device->presets.front()) {
      ImGui::SameLine(0.0f, gap);
    }
    if (DrawCard(preset, card)) {
      settings::settingsApplyPreset(preset);
      leaves = true;
    }
  }
  const ImVec2 size = {style::Px(140.0f), style::Px(44.0f)};
  ImGui::SetCursorPos({ImGui::GetWindowWidth() - style::Px(28.0f) - size.x, ImGui::GetWindowHeight() - style::Px(24.0f) - size.y});
  leaves |= style::Button("Not Now", style::kGrey, size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
  style::EndPanel();
  if (leaves) {
    settings::settingsSet(settings::kPresetsOffered, "true");
    if (settings::settingsUnsaved()) {
      settings::settingsSave();
    }
  }
  return leaves;
}

}  // namespace detip::native::app::launcher

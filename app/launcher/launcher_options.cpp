#include "app/launcher/launcher_options.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <iterator>
#include <span>
#include <string_view>

#include <imgui.h>

#include "app/launcher/launcher_presets.h"
#include "app/launcher/launcher_style.h"
#include "game/settings/settings.h"
#include "platform/platform.h"

namespace detip::native::app::launcher {

namespace {

// An option, and the setting it hangs on with the value that one must have, if any. The settings' own say on what a PC can do
// (Setting::available) asks the game's graphics device, which is not made yet.
struct Option {
  std::string_view setting;
  std::string_view needs = {};
  std::string_view value = {};
  bool is_of_desktop = false;  // for a window among others, left out without a desktop
};

constexpr Option kDisplay[] = {{.setting = settings::kFullscreen, .is_of_desktop = true}, {settings::kWindowSize, settings::kFullscreen, "false", true}, {settings::kResolution}, {settings::kAspectRatio}, {settings::kAspectLetterbox}, {settings::kVsync}, {settings::kFrameLimit}, {settings::kShowFps}};
constexpr Option kGraphics[] = {{settings::kRenderer}, {settings::kImprovedLighting, settings::kRenderer, "deferred"}, {settings::kRayTracing, settings::kRenderer, "deferred"}, {settings::kAntiAliasing}, {settings::kShadowResolution}, {settings::kGrassLayers}, {settings::kFurLayers}, {settings::kFurStyle}, {settings::kLodDistance}, {settings::kFurLodDistance}, {settings::kBloom}, {settings::kDepthOfField}, {settings::kScreenEffects}};
constexpr Option kSound[] = {{settings::kMasterVolume}, {settings::kMute}, {.setting = settings::kMuteInBackground, .is_of_desktop = true}};
constexpr Option kGame[] = {{settings::kSkipStoryIntro}, {settings::kVisitRequirements}, {settings::kLargeDigArea}, {settings::kMoreBags}, {settings::kRumble}};
constexpr Option kOnline[] = {{settings::kLive}, {settings::kSystemLink}};

struct Group {
  const char* name;
  std::span<const Option> options;
};

constexpr Group kGroups[] = {{"Display", kDisplay}, {"Graphics", kGraphics}, {"Sound", kSound}, {"Game", kGame}, {"Online", kOnline}};

// The label of a choice's value; the value itself for one that is not among the choices, such as a window size from the file.
const char* LabelOf(const settings::Setting& setting, const std::string& value) {
  const auto choice = std::ranges::find(setting.choices, value, &settings::SettingChoice::value);
  return choice != setting.choices.end() ? choice->label.c_str() : value.c_str();
}

void DrawControl(const settings::Setting& setting) {
  const std::string value = setting.Value();
  switch (setting.kind) {
    case settings::SettingKind::kBool: {
      bool on = value == "true";
      if (ImGui::Checkbox("##value", &on)) {
        settings::settingsSet(setting.name, on ? "true" : "false");
      }
      break;
    }
    case settings::SettingKind::kNumber: {
      const double scale = setting.percent ? 100.0 : 1.0;
      float number = float(std::strtod(value.c_str(), nullptr) * scale);
      ImGui::SetNextItemWidth(-1.0f);
      if (ImGui::SliderFloat("##value", &number, float(setting.min * scale), float(setting.max * scale), setting.percent ? "%.0f%%" : "%.2f")) {
        settings::settingsSet(setting.name, std::format("{:.2f}", std::clamp(double(number) / scale, setting.min, setting.max)));
      }
      break;
    }
    case settings::SettingKind::kChoice:
      ImGui::SetNextItemWidth(-1.0f);
      if (ImGui::BeginCombo("##value", LabelOf(setting, value))) {
        for (const settings::SettingChoice& choice : setting.choices) {
          const bool is_chosen = choice.value == value;
          if (ImGui::Selectable(choice.label.c_str(), is_chosen)) {
            settings::settingsSet(setting.name, choice.value);
          }
          if (is_chosen) {
            ImGui::SetItemDefaultFocus();
          }
        }
        ImGui::EndCombo();
      }
      break;
    default:
      break;  // bindings and texts have pages of their own in the game
  }
}

}  // namespace

size_t OptionsPage::GroupCount() {
  return std::size(kGroups);
}

OptionsPage::Leaves OptionsPage::Draw() {
  style::BeginPanel("Options", {style::Px(900.0f), style::Px(600.0f)});
  for (size_t i = 0; i < std::size(kGroups); ++i) {
    if (i != 0) {
      ImGui::SameLine();
    }
    if (style::Button(kGroups[i].name, i == group_ ? style::kGreen : style::kGrey, {style::Px(130.0f), style::Px(38.0f)})) {
      group_ = i;
      help_.clear();
    }
  }
  Leaves leaves = Leaves::kNot;
  if (PresetsPage::HasPresets()) {
    ImGui::SameLine();
    if (style::Button("Presets", style::kBlue, {style::Px(130.0f), style::Px(38.0f)})) {
      leaves = Leaves::kToPresets;
    }
  }
  ImGui::Spacing();
  const float footer = style::Px(110.0f);
  ImGui::BeginChild("options", {0.0f, ImGui::GetContentRegionAvail().y - footer}, ImGuiChildFlags_NavFlattened);
  if (ImGui::BeginTable("table", 2, ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_None, 0.55f);
    ImGui::TableSetupColumn("control", ImGuiTableColumnFlags_None, 0.45f);
    for (const Option& option : kGroups[group_].options) {
      const settings::Setting* const setting = settings::settingsFind(option.setting);
      if (setting == nullptr || (option.is_of_desktop && platform::IsWithoutDesktop())) {
        continue;
      }
      ImGui::PushID(setting->name.c_str());
      ImGui::BeginDisabled(!option.needs.empty() && settings::settingsText(option.needs) != option.value);
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(setting->label.c_str());
      const bool is_label_hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
      ImGui::TableNextColumn();
      DrawControl(*setting);
      if (is_label_hovered || ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || ImGui::IsItemFocused()) {
        help_ = setting->help;
      }
      ImGui::EndDisabled();
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  style::ScrollByFinger();
  ImGui::EndChild();
  ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - style::Px(28.0f + 160.0f));
  ImGui::PushStyleColor(ImGuiCol_Text, style::kTextDim);
  style::PushText(style::kSmallText);
  ImGui::TextUnformatted(help_.empty() ? "These and more are on the PC settings screen in the game as well." : help_.c_str());
  style::PopText();
  ImGui::PopStyleColor();
  ImGui::PopTextWrapPos();
  const ImVec2 size = {style::Px(140.0f), style::Px(44.0f)};
  ImGui::SetCursorPos({ImGui::GetWindowWidth() - style::Px(28.0f) - size.x, ImGui::GetWindowHeight() - style::Px(24.0f) - size.y});
  const bool is_menu_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
  if (style::Button("Done", style::kGreen, size) || (!is_menu_open && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))) {
    leaves = Leaves::kToMain;
  }
  style::EndPanel();
  if (leaves != Leaves::kNot && settings::settingsUnsaved()) {
    settings::settingsSave();
  }
  return leaves;
}

}  // namespace detip::native::app::launcher

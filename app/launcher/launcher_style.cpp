#include "app/launcher/launcher_style.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <imgui_internal.h>

#include "platform/platform.h"

namespace detip::native::app::launcher::style {

namespace {

constexpr ImVec2 kLayout = platform::IsWithoutDesktop() ? ImVec2(960.0f, 540.0f) : ImVec2(1280.0f, 720.0f);
constexpr float kPanelMargin = 12.0f;

ImFont* g_plain = nullptr;
ImFont* g_bold = nullptr;
float g_scale = 1.0f;
ImGuiID g_main_button = 0;  // the last one drawn

ImFont* AddFont(const std::filesystem::path& file) {
  const std::u8string path = file.u8string();
  return platform::Exists(file) ? ImGui::GetIO().Fonts->AddFontFromFileTTF(reinterpret_cast<const char*>(path.c_str()), kBodyText) : ImGui::GetIO().Fonts->AddFontDefault();
}

// A colour made lighter (above 1) or darker, its alpha kept.
ImVec4 Shade(ImU32 colour, float by) {
  const ImVec4 c = ImGui::ColorConvertU32ToFloat4(colour);
  return {std::min(c.x * by, 1.0f), std::min(c.y * by, 1.0f), std::min(c.z * by, 1.0f), c.w};
}

}  // namespace

void Init(const std::filesystem::path& folder) {
  g_plain = AddFont(folder / "selawik_regular.ttf");
  g_bold = AddFont(folder / "selawik_semibold.ttf");
  g_scale = 0.0f;
}

void BeginFrame() {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const float scale = std::max(std::min(display.x / kLayout.x, display.y / kLayout.y), 0.5f);
  if (scale == g_scale) {
    return;
  }
  g_scale = scale;
  ImGuiStyle style;
  style.FontSizeBase = kBodyText;
  style.FramePadding = {10.0f, 6.0f};
  style.ItemSpacing = {10.0f, 10.0f};
  style.FrameRounding = 6.0f;
  style.GrabRounding = 6.0f;
  style.PopupRounding = 6.0f;
  style.ScrollbarRounding = 6.0f;
  style.WindowRounding = 10.0f;
  style.WindowBorderSize = 0.0f;
  style.ChildBorderSize = 0.0f;
  style.PopupBorderSize = 0.0f;
  style.Colors[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(kText);
  style.Colors[ImGuiCol_PopupBg] = ImGui::ColorConvertU32ToFloat4(kPanel);
  style.Colors[ImGuiCol_FrameBg] = Shade(kGrey, 0.75f);
  style.Colors[ImGuiCol_FrameBgHovered] = Shade(kGrey, 1.0f);
  style.Colors[ImGuiCol_FrameBgActive] = Shade(kGrey, 1.2f);
  style.Colors[ImGuiCol_Button] = Shade(kBlue, 1.0f);
  style.Colors[ImGuiCol_ButtonHovered] = Shade(kBlue, 1.25f);
  style.Colors[ImGuiCol_ButtonActive] = Shade(kBlue, 0.85f);
  style.Colors[ImGuiCol_Header] = Shade(kBlue, 1.0f);
  style.Colors[ImGuiCol_HeaderHovered] = Shade(kBlue, 1.25f);
  style.Colors[ImGuiCol_HeaderActive] = Shade(kBlue, 0.85f);
  style.Colors[ImGuiCol_CheckMark] = Shade(kGreen, 1.5f);
  style.Colors[ImGuiCol_SliderGrab] = Shade(kGreen, 1.2f);
  style.Colors[ImGuiCol_SliderGrabActive] = Shade(kGreen, 1.5f);
  style.Colors[ImGuiCol_PlotHistogram] = Shade(kGreen, 1.1f);
  style.Colors[ImGuiCol_ScrollbarBg] = {0.0f, 0.0f, 0.0f, 0.0f};
  style.ScaleAllSizes(scale);
  style.FontScaleMain = scale;
  ImGui::GetStyle() = style;
}

float Px(float size) {
  return size * g_scale;
}

void PushText(float size) {
  ImGui::PushFont(g_plain, size);
}

void PushBoldText(float size) {
  ImGui::PushFont(g_bold, size);
}

void PopText() {
  ImGui::PopFont();
}

bool Button(const char* label, ImU32 colour, ImVec2 size, bool enabled) {
  ImGui::BeginDisabled(!enabled);
  ImGui::PushStyleColor(ImGuiCol_Button, Shade(colour, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Shade(colour, 1.2f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, Shade(colour, 0.85f));
  const bool pressed = ImGui::Button(label, size);
  ImGui::PopStyleColor(3);
  ImGui::EndDisabled();
  return pressed;
}

bool MainButton(const char* label, ImU32 colour, ImVec2 size, bool enabled) {
  const bool pressed = Button(label, colour, size, enabled);
  if (enabled && ImGui::GetItemID() != g_main_button) {
    g_main_button = ImGui::GetItemID();
    ImGui::FocusItem();
  }
  // Dear ImGui presses the item in focus only once a direction has made its mark visible.
  const bool is_unmarked = !ImGui::GetCurrentContext()->NavCursorVisible && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
  return pressed || (enabled && is_unmarked && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false)));
}

void BeginPanel(const char* heading, ImVec2 size) {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x * 0.5f, display.y * 0.5f}, ImGuiCond_Always, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({std::min(size.x, display.x - Px(kPanelMargin) * 2.0f), std::min(size.y, display.y - Px(kPanelMargin) * 2.0f)});
  ImGui::PushStyleColor(ImGuiCol_WindowBg, kPanel);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(28.0f), Px(24.0f)));
  ImGui::Begin(heading, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  PushBoldText(kHeadingText);
  ImGui::TextUnformatted(heading);
  PopText();
  ImGui::Spacing();
}

void EndPanel() {
  ImGui::End();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
}

void ScrollByFinger() {
  const ImGuiIO& io = ImGui::GetIO();
  if (io.MouseSource != ImGuiMouseSource_TouchScreen || !ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) || !ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
    return;
  }
  const ImVec2 moved = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
  if (std::abs(moved.y) > std::abs(moved.x)) {
    ImGui::ClearActiveID();  // the finger is not pressing what it began on
    ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
  }
}

}  // namespace detip::native::app::launcher::style

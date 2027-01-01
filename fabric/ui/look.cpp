#include "fabric/ui/look.h"

#include <algorithm>
#include <iterator>

#include "fabric/hash.h"

namespace detip::native::fabric::ui::look {
namespace {

constexpr ImVec4 Hex(uint32_t rgb, float alpha = 1.0f) {
  return {static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f, static_cast<float>(rgb & 0xFF) / 255.0f, alpha};
}

// Unreal Engine 5's editor colours, by what they are for.
constexpr ImVec4 kTitle = Hex(0x0F0F0F);     // title bars, text fields, the darkest
constexpr ImVec4 kRecessed = Hex(0x151515);  // wells and scrollbar tracks
constexpr ImVec4 kPopup = Hex(0x1A1A1A, 0.98f);
constexpr ImVec4 kPanel = Hex(0x242424);  // windows
constexpr ImVec4 kHeader = Hex(0x2F2F2F);
constexpr ImVec4 kControl = Hex(0x383838);  // buttons and drop downs
constexpr ImVec4 kHover = Hex(0x575757);
constexpr ImVec4 kHoverMore = Hex(0x808080);
constexpr ImVec4 kText = Hex(0xC0C0C0);
constexpr ImVec4 kTextDim = Hex(0x7E7E7E);
constexpr ImVec4 kSelect = Hex(0x0070E0);
constexpr ImVec4 kSelectHover = Hex(0x0E86FF);
constexpr ImVec4 kLink = Hex(0x26BBFF);
constexpr ImVec4 kClear = Hex(0x000000, 0.0f);

struct ColourOf {
  ImGuiCol slot;
  ImVec4 colour;
};

constexpr ColourOf kColours[] = {
    {ImGuiCol_Text, kText},
    {ImGuiCol_TextDisabled, kTextDim},
    {ImGuiCol_WindowBg, kPanel},
    {ImGuiCol_ChildBg, kClear},
    {ImGuiCol_PopupBg, kPopup},
    {ImGuiCol_Border, kTitle},
    {ImGuiCol_BorderShadow, kClear},
    {ImGuiCol_FrameBg, kTitle},
    {ImGuiCol_FrameBgHovered, kRecessed},
    {ImGuiCol_FrameBgActive, kRecessed},
    {ImGuiCol_TitleBg, kTitle},
    {ImGuiCol_TitleBgActive, kRecessed},
    {ImGuiCol_TitleBgCollapsed, kTitle},
    {ImGuiCol_MenuBarBg, kRecessed},
    {ImGuiCol_ScrollbarBg, Hex(0x151515, 0.6f)},
    {ImGuiCol_ScrollbarGrab, kControl},
    {ImGuiCol_ScrollbarGrabHovered, kHover},
    {ImGuiCol_ScrollbarGrabActive, kHoverMore},
    {ImGuiCol_CheckMark, kSelectHover},
    {ImGuiCol_SliderGrab, kSelect},
    {ImGuiCol_SliderGrabActive, kSelectHover},
    {ImGuiCol_Button, kControl},
    {ImGuiCol_ButtonHovered, kHover},
    {ImGuiCol_ButtonActive, kRecessed},
    {ImGuiCol_Header, Hex(0x0070E0, 0.42f)},
    {ImGuiCol_HeaderHovered, kControl},
    {ImGuiCol_HeaderActive, kSelect},
    {ImGuiCol_Separator, kRecessed},
    {ImGuiCol_SeparatorHovered, kSelect},
    {ImGuiCol_SeparatorActive, kSelectHover},
    {ImGuiCol_ResizeGrip, Hex(0x575757, 0.4f)},
    {ImGuiCol_ResizeGripHovered, Hex(0x0070E0, 0.7f)},
    {ImGuiCol_ResizeGripActive, kSelectHover},
    {ImGuiCol_InputTextCursor, kText},
    {ImGuiCol_Tab, kRecessed},
    {ImGuiCol_TabHovered, kControl},
    {ImGuiCol_TabSelected, kSelect},
    {ImGuiCol_TabSelectedOverline, kSelect},
    {ImGuiCol_TabDimmed, kRecessed},
    {ImGuiCol_TabDimmedSelected, kControl},
    {ImGuiCol_TabDimmedSelectedOverline, kClear},
    {ImGuiCol_TableHeaderBg, kHeader},
    {ImGuiCol_TableBorderStrong, kTitle},
    {ImGuiCol_TableBorderLight, kRecessed},
    {ImGuiCol_TableRowBg, kClear},
    {ImGuiCol_TableRowBgAlt, Hex(0xFFFFFF, 0.025f)},
    {ImGuiCol_TextLink, kLink},
    {ImGuiCol_TextSelectedBg, Hex(0x0070E0, 0.55f)},
    {ImGuiCol_TreeLines, Hex(0x575757, 0.6f)},
    {ImGuiCol_DragDropTarget, kSelectHover},
    {ImGuiCol_NavCursor, kSelect},
    {ImGuiCol_ModalWindowDimBg, Hex(0x000000, 0.45f)},
};

// The text size the measures below are for; they grow with it.
constexpr float kMeasuredAt = 15.0f;

ImGuiStyle MakeStyle(const ImGuiStyle& before, float text_size) {
  ImGuiStyle style = before;
  for (const ColourOf& entry : kColours) style.Colors[entry.slot] = entry.colour;
  style.WindowRounding = 0.0f;
  style.FrameRounding = style.ChildRounding = style.PopupRounding = 4.0f;
  style.GrabRounding = 2.0f;
  style.TabRounding = 4.0f;
  style.WindowBorderSize = style.PopupBorderSize = style.ChildBorderSize = 1.0f;
  style.FrameBorderSize = style.TabBorderSize = 0.0f;
  style.TabBarOverlineSize = 2.0f;
  style.WindowPadding = {8.0f, 8.0f};
  style.FramePadding = {6.0f, 4.0f};
  style.ItemSpacing = {8.0f, 5.0f};
  style.ItemInnerSpacing = {5.0f, 4.0f};
  style.CellPadding = {5.0f, 3.0f};
  style.IndentSpacing = 16.0f;
  style.ScrollbarSize = 12.0f;
  style.GrabMinSize = 10.0f;
  style.SeparatorTextBorderSize = 1.0f;
  style.WindowTitleAlign = {0.0f, 0.5f};
  style.WindowMenuButtonPosition = ImGuiDir_None;
  style.ScaleAllSizes(text_size / kMeasuredAt);
  return style;
}

struct KindOf {
  std::string_view kind;
  ImVec4 colour;
};

constexpr KindOf kKinds[] = {
    {"Class", Hex(0x3C7DD9)}, {"Enum", Hex(0x4E9E5F)}, {"Struct", Hex(0x2D8C93)}, {"Data table", Hex(0x7A8B3C)}, {"Game texts", Hex(0xA65E8C)}, {"Texture", Hex(0xB05050)},
    {"Map edit", Hex(0xC07A3A)}, {"Material", Hex(0x5BA05B)}, {"Mesh", Hex(0x4AA3B5)}, {"World", Hex(0x7560B8)}, {"Avatar patch", Hex(0xB8823C)},
};

}  // namespace

ImVec4 KindColour(std::string_view kind) {
  if (const auto own = std::find_if(std::begin(kKinds), std::end(kKinds), [kind](const KindOf& entry) { return entry.kind == kind; }); own != std::end(kKinds)) return own->colour;
  ImVec4 colour(0.0f, 0.0f, 0.0f, 1.0f);
  ImGui::ColorConvertHSVtoRGB(static_cast<float>(Hash64().Add(kind).value() % 360) / 360.0f, 0.5f, 0.66f, colour.x, colour.y, colour.z);
  return colour;
}

Scope::Scope(ImFont* font, float text_size) : before_(ImGui::GetStyle()) {
  ImGui::GetStyle() = MakeStyle(before_, text_size);
  ImGui::PushFont(font, text_size);
}

Scope::~Scope() {
  ImGui::PopFont();
  ImGui::GetStyle() = before_;
}

}  // namespace detip::native::fabric::ui::look

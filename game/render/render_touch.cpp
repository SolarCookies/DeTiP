#include "game/render/render_touch.h"

#include <cfloat>

#include <imgui.h>

#include "platform/platform_touch.h"

namespace detip::native::render {

namespace {

using platform::input::TouchControl;
using platform::input::TouchShape;

// The controls stay faint enough to see the garden through, and light up under a finger.
constexpr int kFillAlpha = 70;
constexpr int kHeldFillAlpha = 150;
constexpr int kRimAlpha = 110;
constexpr int kLabelAlpha = 200;
constexpr float kRimShare = 0.05f;    // the rim's width in radii
constexpr float kLabelShare = 1.1f;   // a single letter's size in radii
constexpr float kWordShare = 0.72f;   // a longer label's
constexpr float kThumbShare = 0.42f;  // a stick's thumb in radii of its ring

ImU32 Colour(uint32_t rgb, int alpha) {
  return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, alpha);
}

void DrawStick(ImDrawList* list, const TouchControl& stick) {
  const float thumb = stick.radius * kThumbShare;
  const ImVec2 at(stick.x + stick.pushX * (stick.radius - thumb), stick.y + stick.pushY * (stick.radius - thumb));
  list->AddCircleFilled(ImVec2(stick.x, stick.y), stick.radius, IM_COL32(0, 0, 0, kFillAlpha));
  list->AddCircle(ImVec2(stick.x, stick.y), stick.radius, Colour(stick.colour, kRimAlpha), 0, stick.radius * kRimShare * 0.5f);
  list->AddCircleFilled(at, thumb, Colour(stick.colour, stick.held ? kHeldFillAlpha : kFillAlpha));
}

void DrawButton(ImDrawList* list, const TouchControl& button) {
  const ImVec2 centre(button.x, button.y);
  list->AddCircleFilled(centre, button.radius, button.held ? Colour(button.colour, kHeldFillAlpha) : IM_COL32(0, 0, 0, kFillAlpha));
  list->AddCircle(centre, button.radius, Colour(button.colour, kRimAlpha), 0, button.radius * kRimShare);
  ImFont* const font = ImGui::GetFont();
  const float size = button.radius * (button.label[1] == '\0' ? kLabelShare : kWordShare);
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, button.label);
  list->AddText(font, size, ImVec2(centre.x - extent.x * 0.5f, centre.y - extent.y * 0.5f), Colour(button.colour, kLabelAlpha), button.label);
}

}  // namespace

void renderTouchDraw() {
  ImDrawList* const list = ImGui::GetForegroundDrawList();
  for (const TouchControl& control : platform::input::TouchControls()) {
    if (control.shape == TouchShape::kStick) {
      DrawStick(list, control);
    } else {
      DrawButton(list, control);
    }
  }
}

}  // namespace detip::native::render

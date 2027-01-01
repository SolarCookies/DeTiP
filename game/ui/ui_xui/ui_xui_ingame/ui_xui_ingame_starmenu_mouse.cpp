// ui xui ingame star menu mouse, native only: see ui_xui_ingame_starmenu_mouse.h.

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_mouse.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

#include "game/render/render_device.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "platform/platform_input.h"
#include "render/ui/ui_placement.h"

namespace detip::native::ui {

namespace {

namespace input = platform::input;
using Point = std::array<float, 2>;

// The stick that picks each leaf: the leaves stand round the ring from its top left, across and down, as
// StarMenu::_MeMapPadStickToLeaf turns a direction into a leaf (y up).
constexpr float kDiagonal = 0.70710678f;
constexpr std::array<ml::mlVec2, kStarMenuLeaves> kLeafStick = {{
    {-kDiagonal, kDiagonal}, {0.0f, 1.0f}, {kDiagonal, kDiagonal}, {-1.0f, 0.0f},
    {1.0f, 0.0f}, {-kDiagonal, -kDiagonal}, {0.0f, -1.0f}, {kDiagonal, -kDiagonal},
}};

// How near the ring's middle, as a share of how far the leaves' centres stand from it, the pointer is on the middle.
constexpr float kMiddleShare = 0.4f;

// A leaf's centre on the canvas, and whether it is shown.
struct Leaf {
  Point centre;
  bool shown;
};

// The last look: the menu looked at and where the pointer was in the window.
struct LastLook {
  const uiStarMenu_s* menu = nullptr;
  Point pointer = {};
};

LastLook& Last() {
  static LastLook last;
  return last;
}

// The canvas's 1280 by 720 units to clip units, y up.
Point ToClip(const Point& canvas) {
  return {canvas[0] / render::ui::kCanvasWidth * 2.0f - 1.0f, 1.0f - canvas[1] / render::ui::kCanvasHeight * 2.0f};
}

// The leaves' centres on the canvas, from their buttons' full transforms. False while a leaf has no button.
bool PlaceLeaves(const uiStarMenu_s* self, std::array<Leaf, kStarMenuLeaves>* leaves) {
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    const uiXuiHandle button = self->leafButtons[leaf];
    if (button == 0) {
      return false;
    }
    ml::mlMtx44 xform{};
    uiXuiElementGetFullXForm(button, &xform);
    float width = 0.0f, height = 0.0f;
    uiXuiElementGetBounds(button, &width, &height);
    const float x = width * 0.5f, y = height * 0.5f;
    (*leaves)[leaf].centre = {x * xform.m[0][0] + y * xform.m[1][0] + xform.m[3][0], x * xform.m[0][1] + y * xform.m[1][1] + xform.m[3][1]};
    (*leaves)[leaf].shown = uiXuiElementIsShown(button) != 0;
  }
  return true;
}

// The pointer on the canvas the ring is drawn on, placed as the UI pass places the ring (render/ui/ui_placement.h): in
// the middle, or against the edge it lies wholly to one side of, on the picture where the window shows it (inside the
// black bars Aspect Letterbox may put round it). False while there is no pointer yet.
bool PointerOnCanvas(const std::array<Leaf, kStarMenuLeaves>& leaves, Point* pointer) {
  const input::MouseState& mouse = input::Mouse();
  if (mouse.spaceWidth <= 0.0f || mouse.spaceHeight <= 0.0f || !mouse.hasPosition) {
    return false;
  }
  Point low = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
  Point high = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
  for (const Leaf& leaf : leaves) {
    const Point clip = ToClip(leaf.centre);
    low = {std::min(low[0], clip[0]), std::min(low[1], clip[1])};
    high = {std::max(high[0], clip[0]), std::max(high[1], clip[1])};
  }
  const render::ui::UiAnchor anchor{render::ui::UiPlacement::Side(low[0], high[0]), render::ui::UiPlacement::Side(low[1], high[1])};
  const render::ui::CanvasPlacement placement = render::ui::CanvasPlacement::For(render::renderDeviceDisplayAspect(), anchor);
  const render::RenderPictureRect picture = render::renderDevicePictureRect();
  const Point inPicture = {mouse.x - picture.left * mouse.spaceWidth, mouse.y - picture.top * mouse.spaceHeight};
  *pointer = placement.FromTarget(inPicture, {picture.width * mouse.spaceWidth, picture.height * mouse.spaceHeight});
  return true;
}

// The shown leaf whose direction from the ring's middle is nearest the pointer's; none on the middle itself.
uint32_t PointedLeaf(const std::array<Leaf, kStarMenuLeaves>& leaves, const Point& pointer) {
  Point middle = {};
  for (const Leaf& leaf : leaves) {
    middle = {middle[0] + leaf.centre[0] / kStarMenuLeaves, middle[1] + leaf.centre[1] / kStarMenuLeaves};
  }
  float reach = 0.0f;
  for (const Leaf& leaf : leaves) {
    reach += std::hypot(leaf.centre[0] - middle[0], leaf.centre[1] - middle[1]) / kStarMenuLeaves;
  }
  const float dx = pointer[0] - middle[0], dy = pointer[1] - middle[1];
  const float distance = std::hypot(dx, dy);
  if (distance < reach * kMiddleShare) {
    return kStarMenuNoLeaf;
  }
  uint32_t best = kStarMenuNoLeaf;
  float bestCosine = -2.0f;
  for (uint32_t index = 0; index < kStarMenuLeaves; ++index) {
    const Leaf& leaf = leaves[index];
    const float lx = leaf.centre[0] - middle[0], ly = leaf.centre[1] - middle[1];
    const float size = std::hypot(lx, ly);
    if (!leaf.shown || size <= 0.0f) {
      continue;
    }
    const float cosine = (lx * dx + ly * dy) / (size * distance);
    if (cosine > bestCosine) {
      bestCosine = cosine;
      best = index;
    }
  }
  return best;
}

}  // namespace

bool uiStarMenuMousePointStick(const uiStarMenu_s* self, ml::mlVec2* stick) {
  // Nothing while the mouse is the camera's, or while the pads are held for a screen of the program's own over the ring
  // (the PC settings over the pause ring).
  if (input::MouseCaptured() || input::PadsHeld() || self->scene.scene.rendersToTexture != 0) {
    return false;
  }
  // Only a move of the pointer picks: where it was when the ring opened picks nothing, nor do the leaves moving under a
  // still pointer as the ring opens.
  const input::MouseState& mouse = input::Mouse();
  const Point inWindow = {mouse.x, mouse.y};
  LastLook& last = Last();
  const bool moved = last.menu == self && inWindow != last.pointer;
  last = {self, inWindow};
  std::array<Leaf, kStarMenuLeaves> leaves{};
  Point pointer = {};
  if (!moved || !PlaceLeaves(self, &leaves) || !PointerOnCanvas(leaves, &pointer)) {
    return false;
  }
  const uint32_t pointed = PointedLeaf(leaves, pointer);
  if (pointed == kStarMenuNoLeaf || pointed == self->selected) {
    return false;
  }
  *stick = kLeafStick[pointed];
  return true;
}

}  // namespace detip::native::ui

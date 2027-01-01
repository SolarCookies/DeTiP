// The UI draws' placement and measure (ui_draw.h, ui_placement.h), ported from the old game's native renderer
// (ui_draw.cpp); the recording is ui_draw_frame.cpp.

#include "render/ui/ui_draw.h"

#include <algorithm>

#include "render/ui/ui_placement.h"

namespace detip::native::render::ui {

CanvasPlacement CanvasPlacement::For(float display_aspect, UiAnchor anchor) {
  CanvasPlacement placement;
  if (display_aspect > kCanvasAspect * 1.001f) {
    placement.scale[0] = kCanvasAspect / display_aspect;  // wider: the canvas fits the height
  } else if (display_aspect > 0.0f && display_aspect < kCanvasAspect / 1.001f) {
    placement.scale[1] = display_aspect / kCanvasAspect;  // narrower: the canvas fits the width
  }
  // An anchored scene is moved by what the scale left over, so that its edge meets the screen's.
  placement.offset = {float(anchor.x) * (1.0f - placement.scale[0]), float(anchor.y) * (1.0f - placement.scale[1])};
  return placement;
}

// Canvas x runs right from 0 to 1280 and clip x from -1 to 1; canvas y runs down from 0 to 720 and clip y up from -1 to
// 1. The shader takes clip x to x * scale + offset (the same for y), and the target spreads clip -1 to 1 over its pixels.
std::array<float, 2> CanvasPlacement::ToTarget(const std::array<float, 2>& canvas, const std::array<float, 2>& target_size) const {
  const float clip_x = (canvas[0] / kCanvasWidth * 2.0f - 1.0f) * scale[0] + offset[0];
  const float clip_y = (1.0f - canvas[1] / kCanvasHeight * 2.0f) * scale[1] + offset[1];
  return {(clip_x + 1.0f) * 0.5f * target_size[0], (1.0f - clip_y) * 0.5f * target_size[1]};
}

std::array<float, 2> CanvasPlacement::FromTarget(const std::array<float, 2>& target, const std::array<float, 2>& target_size) const {
  const float clip_x = (target[0] / target_size[0] * 2.0f - 1.0f - offset[0]) / scale[0];
  const float clip_y = (1.0f - target[1] / target_size[1] * 2.0f - offset[1]) / scale[1];
  return {(clip_x + 1.0f) * 0.5f * kCanvasWidth, (1.0f - clip_y) * 0.5f * kCanvasHeight};
}

UiPlacement::UiPlacement(const std::vector<UiDraw>& draws, float display_aspect) : display_aspect_(display_aspect) {
  scale_ = CanvasPlacement::For(display_aspect, {}).scale;
  for (const UiDraw& draw : draws) {
    if (!draw.scene || draw.extent[0] > draw.extent[1] || draw.extent_y[0] > draw.extent_y[1]) {
      continue;
    }
    const Extent extent = {{draw.extent[0], draw.extent[1]}, {draw.extent_y[0], draw.extent_y[1]}};
    auto [it, added] = scene_extents_.try_emplace(draw.scene, extent);
    Extent& scene = it->second;
    scene.x = {std::min(scene.x[0], extent.x[0]), std::max(scene.x[1], extent.x[1])};
    scene.y = {std::min(scene.y[0], extent.y[0]), std::max(scene.y[1], extent.y[1])};
  }
  KeepOnNestedScenes(draws);
}

void UiPlacement::KeepOnNestedScenes(const std::vector<UiDraw>& draws) {
  const auto holds = [](const std::array<float, 2>& outer, const std::array<float, 2>& inner) { return outer[0] <= inner[0] && inner[1] <= outer[1]; };
  for (const UiDraw& draw : draws) {
    const auto nested = scene_extents_.find(draw.scene);
    const auto around = scene_extents_.find(draw.scene_around);
    if (draw.scene_around == 0 || nested == scene_extents_.end() || around == scene_extents_.end()) {
      continue;
    }
    if (holds(nested->second.x, around->second.x) && holds(nested->second.y, around->second.y)) {
      around->second = nested->second;
    }
  }
}

std::array<float, 2> UiPlacement::AnchorOffset(const UiDraw& draw) const {
  if (draw.placed_over_world) {
    return {0.0f, 0.0f};
  }
  Extent extent = {{draw.extent[0], draw.extent[1]}, {draw.extent_y[0], draw.extent_y[1]}};
  if (auto it = scene_extents_.find(draw.scene); draw.scene && it != scene_extents_.end()) {
    extent = it->second;
  }
  UiAnchor anchor;
  if (scale_[0] < 1.0f && extent.x[0] <= extent.x[1]) {
    anchor.x = Side(extent.x[0], extent.x[1]);
  }
  if (scale_[1] < 1.0f && extent.y[0] <= extent.y[1]) {
    anchor.y = Side(extent.y[0], extent.y[1]);
  }
  return CanvasPlacement::For(display_aspect_, anchor).offset;
}

int UiPlacement::Side(float low, float high) {
  return low >= 0.0f ? 1 : high <= 0.0f ? -1 : 0;
}

bool UiPlacement::Scissor(const UiDraw& draw, const std::array<float, 2>& offset, const std::array<float, 2>& target_size, const std::array<int32_t, 4>& full, std::array<int32_t, 4>* out) const {
  *out = full;
  // The canvas as the draw's scene is placed, on each axis the display shows more of than the canvas: what a 16:9 screen
  // showed of the scene, and nothing of what lay beyond it. A draw placed over the world is not held to the canvas, nor
  // one the UI runtime laid out over the whole display.
  const bool hold = !draw.placed_over_world && !draw.wide_layout;
  const bool hold_x = scale_[0] < 1.0f && hold;
  const bool hold_y = scale_[1] < 1.0f && hold;
  if (!draw.scissor && !hold_x && !hold_y) {
    return true;
  }
  std::array<float, 4> rect = {0.0f, 0.0f, kCanvasWidth, kCanvasHeight};
  if (draw.scissor) {
    rect = {std::max(rect[0], float(draw.scissor_rect[0])), std::max(rect[1], float(draw.scissor_rect[1])), std::min(rect[2], float(draw.scissor_rect[2])), std::min(rect[3], float(draw.scissor_rect[3]))};
  }
  // The rectangle's corners through the draw's placement to target pixels. An axis neither scissored nor held keeps the
  // whole target.
  const CanvasPlacement placement = {scale_, offset};
  const std::array<float, 2> top_left = placement.ToTarget({rect[0], rect[1]}, target_size);
  const std::array<float, 2> bottom_right = placement.ToTarget({rect[2], rect[3]}, target_size);
  if (draw.scissor || hold_x) {
    (*out)[0] = std::max(int32_t(top_left[0]), full[0]);
    (*out)[2] = std::min(int32_t(bottom_right[0]), full[2]);
  }
  if (draw.scissor || hold_y) {
    (*out)[1] = std::max(int32_t(top_left[1]), full[1]);
    (*out)[3] = std::min(int32_t(bottom_right[1]), full[3]);
  }
  return (*out)[2] > (*out)[0] && (*out)[3] > (*out)[1];
}

void MeasureExtent(UiDraw* draw) {
  const UiConstants& c = draw->constants;
  float left = 1e30f, right = -1e30f, bottom = 1e30f, top = -1e30f;
  for (const UiVertex& v : draw->vertices) {
    const float px = v.position[0], py = v.position[1];
    float x = 0.0f, y = 0.0f, w = 1.0f;
    switch (draw->program) {
      case UiProgram::kGlyph:  // UiGlyphVS
        x = (px * c.vs[3][0] + py * c.vs[4][0] + c.vs[6][0] - 0.5f) * c.vs[0][0] - 1.0f;
        y = 1.0f - (px * c.vs[3][1] + py * c.vs[4][1] + c.vs[6][1] - 0.5f) * c.vs[0][1];
        break;
      case UiProgram::kIcon: {  // UiIconVS: on the canvas, then divided by the transformed w as the hardware does
        const float rx = px * c.vs[0][0] + py * c.vs[0][1] + c.vs[0][3];
        const float ry = px * c.vs[1][0] + py * c.vs[1][1] + c.vs[1][3];
        x = (rx - c.vs[5][1]) * c.vs[5][0];
        y = (ry - c.vs[5][3]) * -c.vs[5][2] * c.vs[6][1] + c.vs[6][0];
        w = px * c.vs[3][0] + py * c.vs[3][1] + c.vs[3][3];
        break;
      }
      default: {  // XuiPosition: target pixels through WorldViewProj, then InvViewport
        const float tx = px * c.vs[0][0] + py * c.vs[0][1] + c.vs[0][3];
        const float ty = px * c.vs[1][0] + py * c.vs[1][1] + c.vs[1][3];
        const float tw = px * c.vs[3][0] + py * c.vs[3][1] + c.vs[3][3];
        x = tx * c.vs[4][0] + ty * c.vs[4][1] + tw * c.vs[4][3];
        y = tx * c.vs[5][0] + ty * c.vs[5][1] + tw * c.vs[5][3];
        w = tx * c.vs[7][0] + ty * c.vs[7][1] + tw * c.vs[7][3];
        break;
      }
    }
    if (w > 0.0f) {
      left = std::min(left, x / w);
      right = std::max(right, x / w);
      bottom = std::min(bottom, y / w);
      top = std::max(top, y / w);
    }
  }
  if (left <= right) {
    draw->extent[0] = left;
    draw->extent[1] = right;
    draw->extent_y[0] = bottom;
    draw->extent_y[1] = top;
  }
}

bool CoversCanvas(const UiDraw& draw) {
  const float spare_x = 1.0f / kCanvasWidth, spare_y = 1.0f / kCanvasHeight;  // half a canvas pixel in clip units
  return draw.extent[0] <= -1.0f + spare_x && draw.extent[1] >= 1.0f - spare_x && draw.extent_y[0] <= -1.0f + spare_y && draw.extent_y[1] >= 1.0f - spare_y;
}

}  // namespace detip::native::render::ui

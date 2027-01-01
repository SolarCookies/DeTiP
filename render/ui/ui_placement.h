#pragma once

// Where the UI pass's draws go on the screen (ported from the old game's native renderer, ui_placement.h). XUI lays the
// UI out on a 1280 by 720 canvas; the 3D view fills the window whatever its shape (docs/native_renderer.md, Round 7),
// and the UI keeps its proportions on it, scaled to fit:
//
// * On a display wider than 16:9 the canvas fits the height and is drawn narrower. Each XUI scene is anchored as a whole
//   by where it lies on the canvas: one entirely right of the centre to the screen's right edge (the HUD's clock and
//   button prompts), one entirely left of it to the left edge, and one across the centre (dialogs, menus, full screen
//   backgrounds) in the middle.
// * On a display narrower than 16:9 (4:3, 1024 by 768) the canvas fits the width and is drawn shorter, by the same rule
//   turned on its side: a scene entirely above the centre to the screen's top edge, one entirely below it to the bottom
//   edge, one across the centre in the middle.
//
// A scene nested in another is anchored by where it lies itself. What the scene around it draws on top of it goes with it,
// though: a pip's box is a scene of its own inside the pip, and the pip's text, all of it below the centre, stays in the box.
//
// The display's aspect is the frame's (FrameSetup::display_aspect), so the placement follows the window every frame.
//
// Beyond the canvas: XUI scenes keep things just off the canvas that a 16:9 screen never showed, such as the frames of
// the transition wipes (journal_border_with_wipe's border1 is the whole canvas scaled by 1.3, so its orange frame lies
// all round just outside the screen). Where the display shows more than the canvas, each draw is held to the canvas as
// its scene is placed (UiPlacement::Scissor), so every scene shows exactly what a 16:9 screen showed of it, at its
// anchor, and the room beside the canvas shows what lies behind the UI (the 3D view, the journal's backdrop).
//
// A scene the game places over something in the 3D world (a name tag, a speech bubble: UiDraw::placed_over_world) is
// anchored in the middle on every display, and the game turns the 3D view's pixels into canvas units through the same
// placement (CanvasPlacement::FromTarget; game/support/support_cam.cpp), so it sits on its object at any window size.

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "render/ui/ui_draw.h"

namespace detip::native::render::ui {

// The side of the screen a scene is anchored to on each axis (UiPlacement::Side): -1 the left or bottom edge, 1 the right
// or top edge, 0 the middle.
struct UiAnchor {
  int x = 0;
  int y = 0;
};

// The canvas as it is drawn on a display, for a scene of one anchor: its scale about the centre on each axis and its
// anchor offset in clip units, the two the UI shader applies (UiConstants::target, target_y). The one mapping between
// canvas units and a target's pixels; the UI pass's draws, their scissors and the game's world placed UI all use it.
struct CanvasPlacement {
  std::array<float, 2> scale = {1.0f, 1.0f};
  std::array<float, 2> offset = {0.0f, 0.0f};

  // The placement on a display of `display_aspect` (its width over its height) for a scene anchored `anchor`.
  static CanvasPlacement For(float display_aspect, UiAnchor anchor);

  // A canvas point (canvas pixels, y down) to the target pixel it is drawn at (y down) on a target of `target_size`
  // pixels, and back. Points off the canvas map as well: on a wide window the middle anchored canvas leaves room at
  // both sides, and a tag over an object there lies left of 0 or right of 1280 on the canvas.
  std::array<float, 2> ToTarget(const std::array<float, 2>& canvas, const std::array<float, 2>& target_size) const;
  std::array<float, 2> FromTarget(const std::array<float, 2>& target, const std::array<float, 2>& target_size) const;
};

class UiPlacement {
 public:
  UiPlacement(const std::vector<UiDraw>& draws, float display_aspect);

  // The scale every draw is narrowed by about the centre (1 at 16:9 and narrower), and the one every draw is made
  // shorter by (1 at 16:9 and wider).
  float horizontal_scale() const { return scale_[0]; }
  float vertical_scale() const { return scale_[1]; }

  // A draw's anchor offset in clip x and clip y (0 for a draw in the middle, and for one placed over the world).
  std::array<float, 2> AnchorOffset(const UiDraw& draw) const;

  // The side of the screen a scene drawn from `low` to `high` (clip x or clip y on the 16:9 canvas) is anchored to: 1
  // the right or top edge (entirely past the centre), -1 the left or bottom edge (entirely before it), 0 the middle.
  static int Side(float low, float high);

  // A draw's scissor in target pixels (left, top, right, bottom), clipped to `full`: the canvas as the draw's scene is
  // placed (see "Beyond the canvas" above), narrowed to the draw's own rectangle when it is scissored, both scaled and
  // anchored as the draw is. False when nothing is left. `target_size` is the target's width and height in pixels.
  bool Scissor(const UiDraw& draw, const std::array<float, 2>& offset, const std::array<float, 2>& target_size, const std::array<int32_t, 4>& full, std::array<int32_t, 4>* out) const;

 private:
  // A scene's extent: clip x left and right, clip y bottom and top.
  struct Extent {
    std::array<float, 2> x;
    std::array<float, 2> y;
  };

  // Gives a scene whose own draws all lie on a scene nested in it that scene's extent, so that both have one anchor.
  void KeepOnNestedScenes(const std::vector<UiDraw>& draws);

  float display_aspect_ = kCanvasAspect;
  std::array<float, 2> scale_ = {1.0f, 1.0f};
  std::unordered_map<uint32_t, Extent> scene_extents_;
};

}  // namespace detip::native::render::ui

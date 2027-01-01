#pragma once

// ui, wide layout: the screen covering borders laid out over the whole display (docs/native_widescreen.md, "The
// loading screen and the wipes on wide displays"). XUI lays the UI out on a 1280 by 720 canvas, and on a display of
// another shape the renderer draws that canvas in the middle (render/ui/ui_placement.h), so the loading screen and the
// transition wipes, which cover a console's whole screen, left the 3D view showing beside them. Their skin visuals
// (kWideVisuals in ui_wide.cpp) are laid out again for the display instead, nothing stretched:
//
// * Each piece of a border group (the visual's children named border1 to border5) moves toward the side of the screen it
//   lies on by the room beside the canvas: the frames' columns go to the screen's edges at their 16:9 size.
// * A piece across the middle (a frame's top and bottom bands, its nine grid, a long shadow) is parted at the middle:
//   what lies left of it moves left and what lies right moves right, so its ends and corners keep their shape and only
//   its plain middle grows. A small picture across the middle (a circuit trace, a pin) moves whole to its side.
// * A row of the same picture spaced evenly (the pins along the frames) is filled in where it parted, at its spacing.
// * The loading picture (background_image) covers the whole display at its own shape, cut at the top and bottom on a
//   wider display and at the sides on a taller one.
//
// The animation is kept: a group zooming in about the middle carries its pieces with it, so each moves by the room times
// the group's scale. At 16:9 there is no room and nothing changes. The text, the tips and the controls of these scenes
// stay on the canvas in the middle as before.
//
// Scenes' own screen backdrops are laid out over the whole display too (docs/native_widescreen.md, "Scene backdrops on
// wide displays"): a figure that covers the canvas as it stands (the competition lobby's patterned background, the
// start menu's dimming, the attract sequence's dark fill, a transition's cover) has its outline grown by the room,
// parted at its middle, so its texture fill runs on at its own scale and its stroke lies at the display's edges; and a
// few pictures that fill a scene (kWideCoverImages: the splash screens' picture, the cover pictures) cover the display
// at their own shape as the loading picture does.

#include <array>
#include <cstdint>
#include <vector>

#include "ml/ml_types.h"
#include "render/ui/ui_draw.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui::runtime {

// How a draw of a wide visual is laid out.
enum class WideMode : uint8_t {
  kNone,   // as on the canvas
  kShift,  // moved whole toward its side
  kPart,   // parted at the middle, each point toward its own side
  kCover,     // scaled about the canvas's middle to cover the display
  kBackdrop,  // a figure covering the canvas: its outline grown over the display before it is drawn (WideGrowPoint)
};

// A border group as it is posed now: the canvas point its pieces part at (the canvas's middle carried by the group's
// animation) and how far a piece moves toward its side on each axis (the room times the group's scale), in canvas pixels.
struct WideFrame {
  std::array<float, 2> part = {640.0f, 360.0f};
  std::array<float, 2> reach = {0.0f, 0.0f};
};

// What a child of a visual is to the wide layout.
enum class WideChild : uint8_t { kNone, kPieces, kCover };

// The room beside the canvas on a display of `display_aspect`, in canvas pixels on each side: x on a display wider than
// 16:9, y on a taller one, 0 on the other axis.
std::array<float, 2> WideRoom(float display_aspect);

// Whether a skin visual is laid out over the whole display, and what one of its children is to it.
bool IsWideVisual(const Element* visual);
WideChild WideChildOf(const Element* visual, const Element* child);

// A border group's frame, from its full transform to the canvas (`transform`) and the room.
WideFrame WideFrameOf(const Element* group, const ml::mlMtx44& transform, const std::array<float, 2>& room);

// How an element under a border group is laid out: parted for figures, nine grids and pictures wider than kWidePartWidth
// canvas pixels, moved whole for everything else. `transform` is its transform to the canvas.
WideMode WideModeOf(const Element* element, const ml::mlMtx44& transform);

// How a scene's own element outside the screen covering borders is laid out: kBackdrop for a figure that covers the
// canvas as it stands, kCover for one of the pictures that fill a scene, kNone for everything else. `transform` is its
// transform to the canvas.
WideMode WideSceneModeOf(const Element* element, const ml::mlMtx44& transform);

// A point of a backdrop figure's outline (in the figure's own space) grown by the room: moved away from the figure's
// middle toward its side by the room in the figure's own units, so the outline covers the display.
std::array<float, 2> WideGrowPoint(std::array<float, 2> point, const Element* element, const ml::mlMtx44& transform, const std::array<float, 2>& room);

// A draw's vertices moved for its mode (only the programs placed through XuiPosition: solids, textures, images); false
// when the draw is not one they can be. kBackdrop draws are left as drawn (their outline was grown already).
bool WideAdjust(render::ui::UiDraw* draw, WideMode mode, const WideFrame& frame, const std::array<float, 2>& room);

// The copies a row of the same picture needs where it parted: the member drawn again and how far from where it stands,
// in canvas pixels. `members` are a group's children; `transforms` their transforms to the canvas.
struct WideRowCopy {
  const Element* member = nullptr;
  std::array<float, 2> offset = {0.0f, 0.0f};
};
std::vector<WideRowCopy> WideRowCopies(const std::vector<const Element*>& members, const std::vector<ml::mlMtx44>& transforms, const WideFrame& frame);

}  // namespace detip::native::ui::runtime

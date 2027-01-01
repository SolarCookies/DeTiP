#pragma once

// render size, native only: the one place that decides how big the game's frame is drawn (its targets, in pixels), the
// shape of the picture the game frames (the camera and the UI) and the shape it is shown at in the window, from the
// window's drawable size and the player's Resolution, Aspect Ratio and Aspect Letterbox settings (docs/native_settings.md).
//
// With Resolution and Aspect Ratio both Auto (the defaults) the frame is the window's pixel size and the picture its
// shape, so the present fit is 1:1 and nothing is stretched or letterboxed. A fixed Resolution draws the frame at that
// size and the present scales it to the window; one given in lines alone draws that many in the window's own shape, for a
// screen of any shape (a phone's). A fixed Aspect Ratio frames the picture at that shape, as though the window had it.
// Aspect Letterbox then shows the picture at its own shape with black bars where the window is wider or taller, or
// stretches it over the whole window.
//
// The camera frames the picture's shape (cam_main.cpp, through the pixel aspect below) and the UI is placed for it
// (render/ui/ui_placement.h), so the game's HUD and menus always sit inside the picture.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace detip::native::render {

// The player's choice of render size.
struct RenderSizeSetting {
  uint32_t width = 0;   // Resolution: the frame's size in pixels; 0 by 0 for the window's (Auto), 0 by its lines for the picture's shape
  uint32_t height = 0;
  float aspect = 0.0f;  // Aspect Ratio: the picture's width over its height; 0 for Auto (the resolution's, else the window's)
  bool letterbox = true;  // Aspect Letterbox: black bars round a picture of another shape than the window, or stretched

  bool operator==(const RenderSizeSetting&) const = default;
};

// The frame's size in pixels, the shape of the picture it holds and the shape that picture is shown at in the window.
struct RenderSize {
  uint32_t width = 0;
  uint32_t height = 0;
  float display_aspect = 16.0f / 9.0f;  // the picture's width over its height, which the camera and the UI frame
  float shown_aspect = 16.0f / 9.0f;    // the shape the present shows it at: display_aspect, or the window's when stretched

  // The shape of one of the frame's pixels in the picture (1 when the frame keeps the picture's aspect).
  float pixel_aspect() const { return height != 0 && width != 0 ? display_aspect * float(height) / float(width) : 1.0f; }
  bool operator==(const RenderSize&) const = default;
};

// The frame's size for a window of `window_width` by `window_height` pixels (not empty).
inline RenderSize RenderSizeFor(uint32_t window_width, uint32_t window_height, const RenderSizeSetting& setting) {
  const float window_aspect = float(window_width) / float(window_height);
  const bool fixed_size = setting.width != 0 && setting.height != 0;
  RenderSize size;
  size.display_aspect = setting.aspect > 0.0f ? setting.aspect : fixed_size ? float(setting.width) / float(setting.height) : window_aspect;
  size.shown_aspect = setting.letterbox ? size.display_aspect : window_aspect;
  size.width = window_width;
  size.height = window_height;
  if (fixed_size) {
    size.width = setting.width;
    size.height = setting.height;
  } else if (setting.height != 0) {
    size.width = std::max(uint32_t(std::lround(float(setting.height) * size.display_aspect * 0.5f)) * 2, 2u);
    size.height = setting.height;
  } else if (setting.aspect > 0.0f && setting.letterbox) {
    // The largest frame of the picture's shape the window holds, so its pixels stay the window's.
    if (size.display_aspect < window_aspect) {
      size.width = uint32_t(std::lround(float(window_height) * size.display_aspect));
    } else {
      size.height = uint32_t(std::lround(float(window_width) / size.display_aspect));
    }
    size.width = size.width != 0 ? size.width : 1;
    size.height = size.height != 0 ? size.height : 1;
  }
  return size;
}

}  // namespace detip::native::render

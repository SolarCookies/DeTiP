#pragma once

// render_hud, native only: the native program's own heads up display, drawn over the game's frame by the renderer's
// ImGui overlay (render/overlay/overlay.h). The overlay is drawn in window pixels after the game's frame is fitted to the
// window, so the game never sees it and screenshots of the front image (render_screenshots.h) leave it out.
//
// It shows the frame rate in the top left corner (main.cpp's --fps, the PC settings' Show Frame Rate), and the
// program's own screens in the game's look (the PC settings, game/settings/settings_screen.h), which are drawn on ImGui's
// background draw list and so into the game's frame (render/overlay/overlay.h). More readouts go here as tools need them.
//
// The game thread (the one that hands frames to the renderer) owns the ImGui context: renderHudInit once the window
// exists, renderHudCapture once a frame, renderHudShutdown before the window goes.

#include <memory>

namespace detip::native::platform {
class Window;
}

namespace detip::native::render::overlay {
struct OverlayFrame;  // render/overlay/overlay.h
}

namespace detip::native::render {

struct RenderHudOptions {
  bool fps = true;  // the frame rate and frame time in the top left corner
};

// The ImGui context made over the window, its input and display size taken from the platform layer.
void renderHudInit(platform::Window& window, const RenderHudOptions& options);

// The frame rate shown or not from the next frame.
void renderHudSetFps(bool fps);

// The ImGui context let go. Safe without an init.
void renderHudShutdown();

// One frame of the display, counted as a presented frame: what the overlay draws with it, or null when nothing shows.
std::shared_ptr<const overlay::OverlayFrame> renderHudCapture();

}  // namespace detip::native::render

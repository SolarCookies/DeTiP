#pragma once

// The launcher's window: the platform layer's window, the renderer's core on it and an ImGui context, all its own and all
// taken down by Close, so the game then starts as it does without a launcher.

#include <filesystem>
#include <memory>

#include "game/render/render_window_surface.h"
#include "platform/platform_window.h"
#include "render/frame/frame_core.h"
#include "render/frame/frame_textures.h"
#include "render/overlay/overlay.h"

namespace detip::native::app::launcher {

class LauncherWindow {
 public:
  struct Options {
    render::rhi::Driver driver = render::rhi::Driver::kAuto;
    bool validation = false;
    bool hidden = false;
  };

  LauncherWindow() = default;
  ~LauncherWindow() { Close(); }
  LauncherWindow(const LauncherWindow&) = delete;
  LauncherWindow& operator=(const LauncherWindow&) = delete;

  // False (logged) when there is no window or no graphics device for it.
  bool Open(const Options& options);
  void Close();

  // Takes the window's events and begins ImGui's frame; false, with no frame begun, once the player has closed the window.
  bool BeginFrame();
  // Draws what ImGui was given and shows it.
  void EndFrame();
  // EndFrame into a PNG file as well (--launcher shots=<folder>). False (logged) when it could not be written.
  bool EndFrameInto(const std::filesystem::path& file);

  const platform::Window& window() const { return window_; }

 private:
  std::shared_ptr<const render::overlay::OverlayFrame> Render();

  platform::Window window_;
  std::unique_ptr<render::WindowSurface> surface_;
  render::frame::FrameCore core_;
  render::frame::FrameTextures textures_;  // none: the launcher shows only pictures of its own (overlay::CreateImage)
  render::overlay::FrameOverlay overlay_;
  bool has_imgui_ = false;
  bool is_hidden_ = false;
};

}  // namespace detip::native::app::launcher

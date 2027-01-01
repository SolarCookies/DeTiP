#pragma once

// The platform layer's window as the renderer sees any window: the game's device draws on one (render_device.cpp) and the
// launcher on another (app/launcher). The renderer may read the size on its own thread, so the window's thread hands it over
// (Update) when the window reports a resize.

#include <atomic>
#include <cstdint>

#include "platform/platform_window.h"
#include "render/render_surface.h"

namespace detip::native::render {

class WindowSurface final : public Surface {
 public:
  explicit WindowSurface(const platform::Window& window) : window_(window) { Update(window.PixelWidth(), window.PixelHeight()); }

  SurfaceHandle NativeHandle() const override {
    const platform::WindowHandle handle = window_.NativeHandle();
    SurfaceHandle out;
    out.window = handle.window;
    out.display = handle.display;
    out.sdl_window = window_.SdlWindow();
    switch (handle.type) {
      case platform::WindowHandle::Type::kX11: out.type = SurfaceHandle::Type::kX11; break;
      case platform::WindowHandle::Type::kWayland: out.type = SurfaceHandle::Type::kWayland; break;
      case platform::WindowHandle::Type::kCocoa: out.type = SurfaceHandle::Type::kCocoa; break;
      default: out.type = SurfaceHandle::Type::kWin32; break;
    }
    return out;
  }

  SurfaceSize PixelSize() const override {
    const uint64_t size = size_.load(std::memory_order_relaxed);
    return {uint32_t(size), uint32_t(size >> 32)};
  }

  void Update(uint32_t width, uint32_t height) { size_.store(uint64_t{width} | uint64_t{height} << 32, std::memory_order_relaxed); }

 private:
  const platform::Window& window_;
  std::atomic<uint64_t> size_{0};  // the width in the low half, the height in the high, so they are never read half changed
};

}  // namespace detip::native::render

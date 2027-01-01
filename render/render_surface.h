#pragma once

// What the renderer draws onto: a window the platform layer made, seen only as its native handle and its size in
// pixels (docs/native_renderer.md 5). The renderer creates its device and swapchain from the handle itself and never
// calls the window system beyond that; the platform layer never touches the graphics API.
//
// platform's window implements Surface once it lands; until then a program hands the renderer any window
// through it (the smoke test makes a plain Win32 one).

#include <cstdint>

namespace detip::native::render {

// A window as the operating system names it: an HWND on Windows; an X11 window and its Display, or a Wayland surface
// and its wl_display, on Linux; an NSWindow on macOS. Beside it the SDL_Window the platform layer made it with, for a
// backend that presents through SDL (rhi/sdlgpu).
struct SurfaceHandle {
  enum class Type : uint8_t { kWin32, kX11, kWayland, kCocoa };
  Type type = Type::kWin32;
  void* window = nullptr;
  void* display = nullptr;
  void* sdl_window = nullptr;
};

struct SurfaceSize {
  uint32_t width = 0;
  uint32_t height = 0;
  bool empty() const { return width == 0 || height == 0; }
};

class Surface {
 public:
  virtual ~Surface() = default;

  virtual SurfaceHandle NativeHandle() const = 0;
  // The drawable area in pixels; empty while the window is minimised. Read on the render thread.
  virtual SurfaceSize PixelSize() const = 0;
};

}  // namespace detip::native::render

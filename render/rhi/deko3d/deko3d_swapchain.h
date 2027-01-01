#pragma once

// The images the console shows (docs/native_rhi.md 7.5): three on the window's NWindow, at the size the window has. The
// size changes while the program runs, when the console goes into its dock or out of it, and the swapchain is made anew.

#include <array>
#include <cstdint>

#include "render/render_surface.h"
#include "render/rhi/deko3d/deko3d_memory.h"
#include "render/rhi/deko3d/deko3d_resources.h"

namespace detip::native::render::rhi::deko3d {

class Swapchain {
 public:
  // `window` is the NWindow.
  Swapchain(DkDevice device, DkQueue queue, MemoryPool& pool, void* window) : device_(device), queue_(queue), pool_(pool), window_(window) {}
  // The GPU is idle.
  ~Swapchain() { Destroy(); }
  Swapchain(const Swapchain&) = delete;
  Swapchain& operator=(const Swapchain&) = delete;

  // The image to draw this frame's picture into, once `ready` has passed on the GPU; waits while the display holds them
  // all. Null when the size is empty or there is no memory for the images.
  Texture* Acquire(SurfaceSize size, bool vsync, DkFence* ready);
  // The image acquired this frame shown, if there is one, once everything the queue was given before has run. Flushes
  // the queue.
  bool Present();

 private:
  static constexpr uint32_t kImages = 3;  // the least with which presents need not wait for the display's refresh

  bool Make(SurfaceSize size);
  void Destroy();

  DkDevice device_;
  DkQueue queue_;
  MemoryPool& pool_;
  void* window_;
  DkSwapchain handle_ = nullptr;
  std::array<DekoTexture, kImages> images_;
  SurfaceSize size_;
  bool vsync_ = true;  // deko3d's own start
  int acquired_ = -1;
};

}  // namespace detip::native::render::rhi::deko3d

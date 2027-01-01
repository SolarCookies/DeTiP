// The swapchain (deko3d_swapchain.h).

#include "render/rhi/deko3d/deko3d_swapchain.h"

#include "render/render_log.h"

namespace detip::native::render::rhi::deko3d {

Texture* Swapchain::Acquire(SurfaceSize size, bool vsync, DkFence* ready) {
  if (size.empty()) {
    return nullptr;
  }
  if (!handle_ || size.width != size_.width || size.height != size_.height) {
    dkQueueWaitIdle(queue_);
    Destroy();
    if (!Make(size)) {
      return nullptr;
    }
  }
  if (vsync != vsync_) {
    dkSwapchainSetSwapInterval(handle_, vsync ? 1 : 0);
    vsync_ = vsync;
  }
  dkSwapchainAcquireImage(handle_, &acquired_, ready);
  return acquired_ >= 0 ? &images_[acquired_] : nullptr;
}

bool Swapchain::Present() {
  if (acquired_ < 0) {
    return false;
  }
  dkQueuePresentImage(queue_, handle_, acquired_);
  acquired_ = -1;
  return true;
}

bool Swapchain::Make(SurfaceSize size) {
  // Without alpha: what the renderer leaves in the picture's alpha must not let the screen's background through.
  DkImageLayoutMaker layout_maker;
  dkImageLayoutMakerDefaults(&layout_maker, device_);
  layout_maker.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent;
  layout_maker.format = DkImageFormat_RGBX8_Unorm;
  layout_maker.dimensions[0] = size.width;
  layout_maker.dimensions[1] = size.height;
  DkImageLayout layout;
  dkImageLayoutInitialize(&layout, &layout_maker);

  std::array<const DkImage*, kImages> handles;
  for (uint32_t i = 0; i < kImages; ++i) {
    DekoTexture& image = images_[i];
    image.desc = {TextureType::k2D, Format::kRGBA8, size.width, size.height, 1, 1, kUsageColourTarget, "swapchain"};
    image.memory = pool_.Allocate(dkImageLayoutGetSize(&layout), dkImageLayoutGetAlignment(&layout));
    if (!image.memory) {
      Destroy();
      return false;
    }
    dkImageInitialize(&image.image, &layout, image.memory.block, image.memory.offset);
    handles[i] = &image.image;
  }
  DkSwapchainMaker maker;
  dkSwapchainMakerDefaults(&maker, device_, window_, handles.data(), kImages);
  handle_ = dkSwapchainCreate(&maker);
  if (!handle_) {
    Destroy();
    return false;
  }
  // The window keeps the interval it had; a new swapchain sets it again.
  dkSwapchainSetSwapInterval(handle_, vsync_ ? 1 : 0);
  size_ = size;
  LogInfo("deko3d: presenting at {}x{}", size.width, size.height);
  return true;
}

void Swapchain::Destroy() {
  if (handle_) {
    dkSwapchainDestroy(handle_);
    handle_ = nullptr;
  }
  for (DekoTexture& image : images_) {
    pool_.Free(image.memory);
    image.memory = {};
  }
  acquired_ = -1;
}

}  // namespace detip::native::render::rhi::deko3d

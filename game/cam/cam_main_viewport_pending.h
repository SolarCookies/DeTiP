#pragma once

// cam_main, native: the device call meSetViewport makes that has no native version yet.

#include <cstdint>

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::render {

// D3DVIEWPORT9: a viewport in pixels and its depth range.
struct renderViewport_s {
  uint32_t x;
  uint32_t y;
  uint32_t width;
  uint32_t height;
  float minZ;
  float maxZ;
};

// D3DDevice_SetViewport(device, viewport) (the XDK's): the viewport the following draws use. The output viewport of the
// passes' View natively (docs/native_renderer.md 4.3).
void renderDeviceSetViewport(gpu::D3DDevice* device, const renderViewport_s* viewport);

}  // namespace detip::native::render

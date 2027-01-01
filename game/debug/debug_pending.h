#pragma once

// debug, native: what the debug module calls that has no native version yet.

#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (As in cam_pending.h.)
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render

namespace detip::native::video {

// videoMainAfterRender(present, a) (sub_8229B610): the frame presented. (As in app_pending.h.)
void videoMainAfterRender(uint32_t present, uint32_t a);

}  // namespace detip::native::video


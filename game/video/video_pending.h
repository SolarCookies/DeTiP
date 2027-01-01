#pragma once

// video, native: what the video module calls that has no native version yet.

#include <cstdint>

#include "game/video/video_types.h"
#include "platform/platform_win32.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (As in cam_pending.h.)
gpu::D3DDevice* renderGetDevice();

// The device slot meVideoInit fills (0x83DBD514 + 8), null before the first device is made. Read inline.
gpu::D3DDevice* renderGetDeviceSlot();

}  // namespace detip::native::render

namespace detip::native::video {

// meVideoInit(params) (sub_8229BA80): the device made from the params. (As in app_scene_pending.h.)
void meVideoInit(videoParams_s* params);

// videoMainSetXDKScreenSaver(on) (sub_82B0A9A8): the console's screen saver turned on or off.
void videoMainSetXDKScreenSaver(uint32_t on);

}  // namespace detip::native::video

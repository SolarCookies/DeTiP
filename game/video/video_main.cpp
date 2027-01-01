// video_main, native: the video mode the game runs in: the tiles a frame needs, the device to draw with, a mode flag,
// and the mode's set up at boot.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/video/video.h"
#include "game/video/video_pending.h"

namespace detip::native::video {

videoMainWorkspace_s* videoMainGetWorkspace() {
  static videoMainWorkspace_s* const workspace = static_cast<videoMainWorkspace_s*>(AllocateCleared(sizeof(videoMainWorkspace_s)));
  return workspace;
}

videoParams_s* videoMainGetParams() {
  return &videoMainGetWorkspace()->params;
}

int32_t* videoMainGetResetPending() {
  return &videoMainGetWorkspace()->resetPending;
}

const uint32_t* videoMainGetModeFlags() {
  return videoMainGetWorkspace()->modeFlags;
}

gpu::D3DDevice** videoMainGetDeviceOverride() {
  static gpu::D3DDevice* device = nullptr;
  return &device;
}

// videoMainGetNumberOfRequiredTiles(): 2 or 4 for a tiled frame by its tiling mode, else 1.
uint32_t videoMainGetNumberOfRequiredTiles() {
  const videoParams_s& params = videoMainGetWorkspace()->params;
  if (static_cast<int32_t>(params.tiling) != 2) {
    return 1;
  }
  const int32_t mode = params.tilingMode;
  if (mode == 1) {
    return 2;
  }
  if (mode == 2) {
    return 4;
  }
  return 1;
}
DETIP_NATIVE(sub_8229B7A8, videoMainGetNumberOfRequiredTiles);

// videoMainGetD3DDevice(): the device to draw with: the override when there is one, else the main device.
gpu::D3DDevice* videoMainGetD3DDevice() {
  gpu::D3DDevice* const device = *videoMainGetDeviceOverride();
  if (device != nullptr) {
    return device;
  }
  return render::renderGetDevice();
}
DETIP_NATIVE(sub_8229B7E8, videoMainGetD3DDevice);

// videoMainGetSettingEnabled() (name proposed): whether the front buffer's users (+228) are above 0.
int32_t videoMainGetSettingEnabled() {
  return videoMainGetWorkspace()->frontBufferUsers > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8229B808, videoMainGetSettingEnabled);

// videoMainInit(): the video params set for a tiled 1280 by 720 frame (wide screen when the console's mode is, or was
// set before), the device made from them (meVideoInit), the safe area taken from them, and the screen saver turned off
// with +168 set around the call. The first video mode asked for is not used.
void videoMainInit() {
  videoMainWorkspace_s* workspace = videoMainGetWorkspace();
  videoParams_s& params = workspace->params;
  videoMode_s mode{};
  workspace->frontBufferUsers = 0;
  params = videoParams_s{};
  platform::GetVideoMode(&mode);
  params.tiling = 2;
  params.width = 1280;
  params.height = 720;
  params.unknown_10 = 0x200000;
  params.unknown_14 = 0x8000;
  params.unknown_18 = 1;
  params.unknown_1C = 2;
  params.unknown_1E = 1;
  params.unknown_21 = 1;
  const int32_t wideScreen = workspace->wideScreen;
  gpu::D3DDevice* const device = render::renderGetDeviceSlot();
  params.deviceUnset = device == nullptr ? 1 : 0;
  params.wideScreen = wideScreen != 0 ? 1 : 0;
  platform::GetVideoMode(&mode);
  if (mode.isWideScreen != 0) {
    workspace->wideScreen = 1;
    params.wideScreen = 1;
  }
  meVideoInit(&params);
  workspace->resetPending = 0;
  videoSafeAreaUpdateFromParams(&params);
  workspace->initialising = 1;
  videoMainSetXDKScreenSaver(0);
  workspace->initialising = 0;
}
DETIP_NATIVE(sub_8229AF50, videoMainInit);

}  // namespace detip::native::video

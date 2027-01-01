#pragma once

// video, native: the video mode the game runs in, its present parameters and the safe area (stage 1 game/video).

#include <cstdint>

#include "game/video/video_types.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::video {

// The render globals (made cleared on first use, as the guest's start cleared), and parts of them other modules read.
videoMainWorkspace_s* videoMainGetWorkspace();
videoParams_s* videoMainGetParams();
int32_t* videoMainGetResetPending();
const uint32_t* videoMainGetModeFlags();

// The device override (0x83DBD524), a device to draw with instead of the main one.
gpu::D3DDevice** videoMainGetDeviceOverride();

// video_main.cpp
uint32_t videoMainGetNumberOfRequiredTiles();
gpu::D3DDevice* videoMainGetD3DDevice();
int32_t videoMainGetSettingEnabled();
void videoMainInit();

// video_device.cpp: the device made on the platform's window with the renderer on it, the frame begun, its 3D part
// ended and the frame presented, the screen saver, and the settings and loading screen words other modules read inline.
void meVideoInit(videoParams_s* params);
void videoMainBeginTiling(uint32_t clearFlags);
void videoMainFollowFrameSize();  // native only
void videoMainFinishTiling(uint32_t a);
void videoMainAfterRender(uint32_t holdFrame, uint32_t setInterval);
void videoMainSetXDKScreenSaver(uint32_t on);
int32_t videoSettingsGetWidth();
int32_t videoSettingsGetHeight();
uint32_t videoSettingsGetWidescreen();
uint32_t videoMainGetWideScreen();
int32_t* videoMainGetLoadingScreenUsers();
uint32_t* videoMainGetLoadingScreenLastTick();

// video_safearea.cpp
void meCreatePresentParams(const videoParams_s* settings, videoPresentParams_s* params);
void videoSafeAreaUpdateFromParams(videoParams_s* params);

}  // namespace detip::native::video

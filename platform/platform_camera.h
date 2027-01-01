#pragma once

// platform camera: the Xbox Live Vision camera (XCam) as the game calls it. A PC has no Vision camera, and this layer
// does not make one up: it is the camera library on a console with no camera plugged in. Starting it and making its
// video stream work, its status is never attached, and a frame read fails with "device not connected". The game's own
// vision code (VisionGlobal, the camera's tick and the card reader) runs on top as it does on such a console and never
// gets past waiting for the camera (docs/native_vision.md).

#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::platform::camera {

// XCamGetStatus's answers (the XCAMDEVICESTATE the USB camera reports): none plugged in, plugged in and starting, and
// attached and ready. Natively always kStatusDisconnected.
inline constexpr uint32_t kStatusDisconnected = 0;
inline constexpr uint32_t kStatusStarting = 1;
inline constexpr uint32_t kStatusAttached = 2;

// What a frame read answers when no camera is plugged in (ERROR_DEVICE_NOT_CONNECTED). A read the camera started
// answers kIoPending (997) and finishes through its overlapped.
inline constexpr uint32_t kErrorDeviceNotConnected = 1167;

// XCamInitialize (sub_82ACEFD0): the camera library started. Nothing natively.
void Initialize();

// XCamShutdown (sub_82ACF0F8): the camera library stopped. Nothing natively.
void Shutdown();

// XCamGetStatus (sub_82ACF198): whether a camera is attached. Always kStatusDisconnected natively.
uint32_t GetStatus();

// XCamSetConfig (sub_82ACF348) and XCamSetView (sub_82ACF388), without an overlapped: a camera setting and its view.
// The game only sets them once a camera is attached; natively there is none to set.
void SetConfig(uint32_t id, uint32_t value);
void SetView(uint32_t view, uint32_t a, uint32_t b);

// XCamCreateVideo (sub_82ACF7D8): the camera's video stream. On the console it is made even with no camera plugged in;
// natively there is no stream to make, so it is null, which the game only hands back to VideoStart and VideoReadFrame.
void* CreateVideo();

// The video stream started at a frame size and rate (IXCamVideo's slot 2). The game only starts it once a camera is
// attached; natively nothing.
void VideoStart(void* video, uint32_t frameSize, uint32_t framesPerSecond, uint32_t a);

// A frame read into texels of the given pitch, finishing through `overlapped` (IXCamVideo's slot 3): kIoPending when
// started, else the error. Natively kErrorDeviceNotConnected, the overlapped untouched.
uint32_t VideoReadFrame(void* video, uint8_t* texels, uint32_t pitch, overlapped_s* overlapped);

}  // namespace detip::native::platform::camera

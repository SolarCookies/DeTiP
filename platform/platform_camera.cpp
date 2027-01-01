// platform camera (platform_camera.h): the camera library with no camera plugged in.

#include "platform/platform_camera.h"

namespace detip::native::platform::camera {

void Initialize() {
}

void Shutdown() {
}

uint32_t GetStatus() {
  return kStatusDisconnected;
}

void SetConfig(uint32_t, uint32_t) {
}

void SetView(uint32_t, uint32_t, uint32_t) {
}

void* CreateVideo() {
  return nullptr;
}

void VideoStart(void*, uint32_t, uint32_t, uint32_t) {
}

uint32_t VideoReadFrame(void*, uint8_t*, uint32_t, overlapped_s*) {
  return kErrorDeviceNotConnected;
}

}  // namespace detip::native::platform::camera

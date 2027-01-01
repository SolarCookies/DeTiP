// video_main_ida, native: the loading screen drawn once more while a load holds the frame, at most every 33 ms: the
// UI's animations run by the time since the last frame (at most 0.2 s) and drawn over black into the front buffer,
// which is swapped; then the camera's ortho mode left, the files, the audio and the font cache ticked. Retail
// 0x8229B828, never decompiled in stage 1 game/video/video_main.cpp, so converted straight from the IDB.

#include "game/video/video_main_ida.h"

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/fs/fs.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_pending.h"

namespace detip::native::video {

namespace {

// The least milliseconds between two frames (33), the most seconds the UI's animations step by (0x820C92DC), and the
// milliseconds to seconds (0x8204A4A0).
constexpr uint32_t kFrameMilliseconds = 33;
constexpr float kMostStep = std::bit_cast<float>(0x3E4CCCCDu);       // 0.2
constexpr float kMillisecond = std::bit_cast<float>(0x3A83126Fu);    // 0.001
constexpr float kClearDepth = 1.0f;                                 // 0x8215C734

// The clear: colour, depth and stencil, to black (the original unpacks the colour 0 into floats).
constexpr uint32_t kClearAll = 0x3F;
constexpr float kBlack[4] = {0.0f, 0.0f, 0.0f, 0.0f};

// The virtual camera's aspect that follows the display (3), and the display's aspect that needs the output viewport
// worked out again (1).
constexpr uint32_t kAspectFromDisplay = 3;
constexpr uint32_t kAspectNarrow = 1;

// camMainDisableMode's mode that puts the viewport back.
constexpr uint32_t kCamModeViewport = 1;

}  // namespace

// videoMainUpdateUILoadingScreen(): while the loading screen has users and 33 ms or more passed since its last frame:
// the post colour target cleared to black, the full screen viewport set (and on a narrow display without a wide
// screen, the output viewport worked out again and set), the depth state put back for the UI, the UI's animations run
// and the UI drawn, the target resolved into the front buffer and swapped, the viewport put back, and the files, the
// audio and the font cache ticked.
void videoMainUpdateUILoadingScreen() {
  if (*videoMainGetLoadingScreenUsers() <= 0) {
    return;
  }
  const uint32_t now = platform::TickCount();
  const uint32_t elapsed = now - *videoMainGetLoadingScreenLastTick();
  if (elapsed < kFrameMilliseconds) {
    return;
  }
  const float seconds = static_cast<float>(elapsed) * kMillisecond;
  const float step = std::min(seconds, kMostStep);
  render::SetPostColourRenderTarget();
  render::ClearTarget(kClearAll, kBlack, kClearDepth, 0);
  render::SetFullScreenViewport();
  cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  camera->D3DViewportIsDirty = 0;
  if (videoMainGetWideScreen() == 0) {
    uint32_t aspect = camera->virtCam->aspectType;
    if (aspect == kAspectFromDisplay) {
      aspect = camera->viewportAspect;
    }
    if (aspect == kAspectNarrow) {
      camera->outputViewportIsDirty = 1;
      gpu::D3DDevice* device = render::renderGetDevice();
      camera->D3DViewportIsDirty = 1;
      cam::meUpdateOutputViewport();
      cam::meSetViewport(device);
    }
  }
  render::SetUsingFloatingPointDepthBuffer(0);
  render::ResetDepthStateForUi();
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  ui::XuiSystem_c__RunAnims(system, step);
  ui::XuiSystem_c__Draw(ui::uiSystemInstGetXuiSystem(), 0);
  render::ResolveToFrontBuffer(kClearDepth);
  render::SetUsingFloatingPointDepthBuffer(0);
  render::ResetDepthStateForUi();
  render::SynchronizeToPresentationInterval();
  render::SwapFrontBuffer();
  cam::camMainDisableMode(kCamModeViewport, render::renderGetDevice());
  fs::fsTick();
  audio::audioMainTick();
  if (fontcache::CFontCache* cache = fontcache::fontCacheGetCache(); cache != nullptr) {
    fontcache::CFontCache__UpdateCache(cache);
  }
  *videoMainGetLoadingScreenLastTick() = now;
}
DETIP_NATIVE(sub_8229B828, videoMainUpdateUILoadingScreen);

}  // namespace detip::native::video

#pragma once

// video main (from the IDB), native (stage 2): videoMainUpdateUILoadingScreen (retail 0x8229B828, never decompiled in
// stage 1 game/video/video_main.cpp, converted straight from the IDB), and the video, render and font cache calls it
// makes that are not native yet.

#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::gpu {

struct D3DDevice;  // the render device

}  // namespace detip::native::gpu

namespace detip::native::video {

void videoMainUpdateUILoadingScreen();

// The loading screen's users (0x83A5618C, drawn while above 0) and the tick count it was last drawn at (0x83A56190).
// Read and written inline.
int32_t* videoMainGetLoadingScreenUsers();
uint32_t* videoMainGetLoadingScreenLastTick();

// Whether the display is wide (Me_144.wideScreen, 0x83A561F0). Read inline.
uint32_t videoMainGetWideScreen();

}  // namespace detip::native::video

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (As in cam_pending.h.)
gpu::D3DDevice* renderGetDevice();

// A frame of the loading screen, as the original drives the device: the post colour surface made the render target
// (D3DDevice_SetRenderTarget, sub_826582B8), cleared (D3DDevice_ClearF, sub_8265A368: flags, colour, depth, stencil),
// the full screen viewport set (sub_82658000), the floating point depth flag cleared and the depth state put back for
// the UI (the device's +0x2934 bits 4 to 6 set to 3, dirty bits 0x800 and 0x20000), the target resolved into the front
// buffer (D3DDevice_Resolve, sub_82666118), the presentation interval waited for (sub_8266F648) and the front buffer
// swapped (D3DDevice_Swap, sub_8266FBB0).
void SetPostColourRenderTarget();
void ClearTarget(uint32_t flags, const float* colour, float depth, uint32_t stencil);
void SetFullScreenViewport();
void SetUsingFloatingPointDepthBuffer(uint32_t on);
void ResetDepthStateForUi();
void ResolveToFrontBuffer(float clearDepth);
void SynchronizeToPresentationInterval();
void SwapFrontBuffer();

}  // namespace detip::native::render

namespace detip::native::fontcache {

// The glyph cache (g_fontCache, 0x82C3A61C, null until fontRendererInit makes it) and CFontCache::UpdateCache(cache)
// (sub_82AD2000).
struct CFontCache;
CFontCache* fontCacheGetCache();
void CFontCache__UpdateCache(CFontCache* cache);

}  // namespace detip::native::fontcache

namespace detip::native::cam {

// meSetViewport(device) (sub_821F0D18). (As in cam_pending.h.)
void meSetViewport(gpu::D3DDevice* device);

}  // namespace detip::native::cam

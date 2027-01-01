// video_device, native: the render device made in meVideoInit, now the platform's window with the renderer on it
// (game/render/render_device.h); the frame begun and its 3D part ended (videoMainBeginTiling, videoMainFinishTiling);
// the screen saver; and the settings and loading screen words other modules read inline, which answer from the real
// window. None of these were decompiled in stage 1; they are converted from the IDB (retail addresses in the markers).

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/draw/draw_postprocess/draw_postprocess_render.h"
#include "game/gl/gl_model.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/thread/thread.h"
#include "game/video/video.h"
#include "game/video/video_main_ida.h"  // cam::meSetViewport
#include "platform/platform_window.h"

namespace detip::native::video {

namespace {

// The tiled frame: params.tiling 2 with tiling mode 1 (two tiles) or 2 (four).
constexpr uint32_t kTiled = 2;
constexpr uint8_t kTwoTiles = 1;
constexpr uint8_t kFourTiles = 2;

// A tile's width is a multiple of 64 texels; the main surfaces' sides are multiples of 32.
constexpr uint32_t kTileAlign = 64;
constexpr uint32_t kSurfaceAlign = 32;

// The clear colour's bytes to floats: 1 / 255 in single precision, as the original multiplies.
constexpr float kByteToUnit = 0.0039215689f;

// camMainDisableMode's mode that puts the viewport back.
constexpr uint32_t kCamModeViewport = 1;

// videoMainFinishTiling's bits, and the render manager's job of the depth of field and the fog.
constexpr uint32_t kFinishDepthOfField = 1;
constexpr uint32_t kFinishExposureBloom = 2;

// The scene effect stages the end of the 3D part draws: 3 after the depth of field and fog (only with them on), 4
// after the exposure and bloom.
constexpr uint32_t kEffectStageAfterDepthOfField = 3;
constexpr uint32_t kEffectStageAfterBloom = 4;
constexpr uint32_t kJobDofFog = 5;

uint32_t AlignUp(uint32_t value, uint32_t multiple) {
  return (value + multiple - 1) & ~(multiple - 1);
}

// The console's wide screen flag: set for a 16:9 television, clear for a 4:3 one. With it clear the game squeezed its
// 1280 by 720 picture onto the 4:3 screen and drew for that: the camera at 4:3, its 4:3 layouts in place of the scenes
// made for wide screens (meDrawNormalPass skips those), the speech bubbles and HUD moved for the squeeze. Natively
// nothing is squeezed on any window: the camera frames the window's own shape (cam_main.cpp) and the UI keeps its 16:9
// canvas's proportions (render/ui/ui_placement.h), so the game always runs as on a wide television.
constexpr bool kWide = true;

// The frame's tiles (two or four of a multiple of 64 texels, the last taking the rest) and the main surfaces' size from
// them, for a back buffer of `width` by `height`; without tiling the surfaces are the back buffer's size.
void SetTiles(videoMainWorkspace_s* workspace, uint32_t width, uint32_t height) {
  const videoParams_s& settings = workspace->params;
  if (settings.tiling == kTiled && (settings.tilingMode == kTwoTiles || settings.tilingMode == kFourTiles)) {
    const uint32_t count = settings.tilingMode == kTwoTiles ? 2 : 4;
    uint32_t widest = 0;
    uint32_t left = 0;
    for (uint32_t i = 0; i < count; ++i) {
      uint32_t tileWidth = AlignUp(width / count, kTileAlign);
      if (i == count - 1) {
        tileWidth = width - left;
      }
      widest = std::max(widest, tileWidth);
      const uint32_t right = tileWidth + left;
      workspace->tiles[i] = {left, 0, right, height};
      left = right;
    }
    workspace->tiledWidth = AlignUp(widest, kSurfaceAlign);
    workspace->tiledHeight = AlignUp(workspace->tiles[0].bottom, kSurfaceAlign);
  } else {
    workspace->tiledWidth = width;
    workspace->tiledHeight = height;
  }
}

// The camera's full screen viewport (its D3DVIEWPORT9 bytes, camMainInit's).
render::renderViewport_s FullScreenViewport() {
  render::renderViewport_s viewport;
  static_assert(sizeof(viewport) == sizeof(cam::camMainWorkspace_s::FullScreenViewport));
  std::memcpy(&viewport, cam::camMainGetWorkspace()->FullScreenViewport, sizeof(viewport));
  return viewport;
}

}  // namespace

// meVideoInit(params): the device made from the params' present parameters; the device of the calling thread's model
// draws set to it; the frame's tiles worked out (two or four tiles of a multiple of 64 texels, the last taking the
// rest) and the main surfaces' size from them, the front buffer index cleared; the shared screen targets made
// (drawOffscreenInit) and the device made the target of the thread's model draws.
//
// Natively Direct3D_CreateDevice is the platform's window with the renderer on it, made once at the present
// parameters' size (render::renderDeviceCreate); a second call (the video set up again) keeps both. The second device
// the original made for recording command buffers has no native counterpart (the passes are built by their own jobs),
// and the front buffers and the main and post surfaces it released and made again are the renderer's named targets,
// made with each frame at its size. The device word it set (+0x2E4C) is device state the renderer does not have. The
// back buffer is the frame's (the window's drawable size, game/render/render_size.h): its size goes into the params,
// and the wide screen word is always set (kWide).
void meVideoInit(videoParams_s* params) {
  videoPresentParams_s present;
  meCreatePresentParams(params, &present);
  gpu::D3DDevice* const device = render::renderDeviceCreate(present.words[0], present.words[1]);
  gl::glModelSetTargetDevice(device);  // the model workspace's device of this thread slot (a thread local natively)

  videoMainWorkspace_s* const workspace = videoMainGetWorkspace();
  if (device != nullptr) {
    params->width = render::renderDevicePixelWidth();
    params->height = render::renderDevicePixelHeight();
    params->wideScreen = kWide ? 1 : 0;
    workspace->wideScreen = kWide ? 1 : 0;
  }

  SetTiles(workspace, params->width, params->height);
  workspace->frontBufferIndex = 0;
  render::drawOffscreenInit();
  gl::glModelSetTargetDevice(device);
}
DETIP_NATIVE(sub_8229BA80, meVideoInit);

// videoMainBeginTiling(clearFlags): the frame begun: the output viewport worked out again and set, the main colour and
// depth surfaces made the targets, tiling begun with the colour cleared to the clear colour and the depth to 0 (the
// depth runs 1 to 0), the full screen viewport with that depth range, the depth state for it, and the floating point
// depth flag set. Without tiling, a plain clear by the flags instead.
//
// Natively the frame is the renderer's (render::renderDeviceBeginFrame): its script clears kMain to the clear colour
// and kMainDepth to 0 at the opaque pass, tiled or not, and the passes carry their own depth state, so the clear flags
// and the device's state words have nothing left to say.
void videoMainBeginTiling([[maybe_unused]] uint32_t clearFlags) {
  videoMainFollowFrameSize();
  videoMainWorkspace_s* const workspace = videoMainGetWorkspace();
  cam::camMainGetWorkspace()->outputViewportIsDirty = 1;
  const float colour[3] = {
      static_cast<float>(workspace->clearColour[1]) * kByteToUnit,
      static_cast<float>(workspace->clearColour[2]) * kByteToUnit,
      static_cast<float>(workspace->clearColour[3]) * kByteToUnit,
  };
  gpu::D3DDevice* const device = render::renderGetDevice();
  cam::meUpdateOutputViewport();
  cam::meSetViewport(device);
  render::renderDeviceBeginFrame(colour);
  const render::renderViewport_s viewport = {0, 0, workspace->params.width, workspace->params.height, 1.0f, 0.0f};
  render::renderDeviceSetViewport(device, &viewport);
  workspace->reversedDepth = 1;
}
DETIP_NATIVE(sub_8229B080, videoMainBeginTiling);

// Native only. On the console the back buffer's size was fixed at the boot; natively the frame follows the window
// (game/render/render_size.h). When its size changed, the words meVideoInit, videoMainInit and camMainInit set from the
// boot's size are set again from the new one: the back buffer's size in the params, the frame's tiles, the safe area,
// and the main camera's full screen viewport and its viewport (the whole back buffer, as meRender fits it), with its
// view, projection and viewports marked to be worked out again (its aspect is the viewport's shape, cam_main.cpp). The
// wide screen words stay set (kWide). Called as each frame begins, before the camera's viewport is set for it.
void videoMainFollowFrameSize() {
  const uint32_t width = render::renderDevicePixelWidth();
  const uint32_t height = render::renderDevicePixelHeight();
  videoMainWorkspace_s* const workspace = videoMainGetWorkspace();
  videoParams_s& params = workspace->params;
  if (width == 0 || height == 0 || (params.width == width && params.height == height)) {
    return;
  }
  params.width = width;
  params.height = height;
  SetTiles(workspace, width, height);
  videoSafeAreaUpdateFromParams(&params);

  cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  const render::renderViewport_s full = {0, 0, width, height, 1.0f, 0.0f};
  std::memcpy(camera->FullScreenViewport, &full, sizeof(full));
  cam::camMainSetViewport(0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height));
  camera->viewIsDirty = 1;
  camera->projIsDirty = 1;
  camera->outputViewportIsDirty = 1;
  camera->D3DViewportIsDirty = 1;
}

// videoMainFinishTiling(a): the 3D part of the frame ended: the full screen viewport set, tiling ended with kMain
// resolved into the scene colour, the post surface made the target, then by a's bits the depth of field and fog (bit
// 0, when its parameters are set: job 5 and the composite, the scene effects of stage 3) or the plain scene copy, the
// exposure and bloom (bit 1) and the scene effects of stage 4; then the viewport put back.
//
// Natively the resolves and the scene copy are the frame script's copies, and the depth of field and the bloom the post
// module's records in kDofFog (job 5's) and kExposureBloom; the scene effects' stages draw into kSceneEffects3 and 4.
void videoMainFinishTiling(uint32_t a) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  const render::renderViewport_s viewport = FullScreenViewport();
  render::renderDeviceSetViewport(device, &viewport);
  cam::camMainGetWorkspace()->D3DViewportIsDirty = 0;
  if (app::appScene_s* const scene = app::appSceneGetActiveScene(); scene != nullptr) {
    if ((a & kFinishDepthOfField) != 0 && post::postDepthOfFieldIsOn()) {
      rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobDofFog, 0, 0, nullptr);
      scene::sceneEffectsDrawStage(scene->effect.lists, kEffectStageAfterDepthOfField);
    }
    if ((a & kFinishExposureBloom) != 0) {
      post::postExposureBloomComposite(reinterpret_cast<const draw::postParamsCopy_s*>(scene->postParams));
    }
    scene::sceneEffectsDrawStage(scene->effect.lists, kEffectStageAfterBloom);
  }
  cam::camMainDisableMode(kCamModeViewport, device);
}
DETIP_NATIVE(sub_8229B2A8, videoMainFinishTiling);

// videoMainAfterRender(holdFrame, setInterval): the frame presented. While the loading screen has users it is drawn
// instead (and nothing else). Otherwise the device's command buffer kicked off and its fence kept (+0xE0), the full
// screen viewport set and marked current, the post colour target resolved into the front buffer of the index (the
// one not shown), the floating point depth flag cleared and the depth state reset for the next frame; with
// setInterval the presentation interval chosen, every retrace while the ui game is held (a cutscene blending in) and
// every second one otherwise; then the wait for the interval and the swap: holdFrame swaps to the front buffer shown
// already (the new frame is not shown, as when the scene's main pass of the frame before was not rendered) and keeps
// the index, else the new one is shown and the index flips; then the viewport put back.
//
// Natively the frame is the renderer's (render::renderDeviceEndFrame through the swap): its frame script resolves the
// post target into the front buffer and its present follows the display's own rate, so the kick off, the fence, the
// device's depth state and the presentation interval have no counterpart, and a held frame is one the renderer shows the
// last picture for. The frames after a scene was pushed or popped are held: its render jobs were dropped, so the first of
// them has only the sky and the ui.
void videoMainAfterRender(uint32_t holdFrame, [[maybe_unused]] uint32_t setInterval) {
  videoMainWorkspace_s* const workspace = videoMainGetWorkspace();
  if (*videoMainGetLoadingScreenUsers() > 0) {
    render::renderDeviceDropFrame();
    videoMainUpdateUILoadingScreen();
    return;
  }
  render::SetFullScreenViewport();
  cam::camMainGetWorkspace()->D3DViewportIsDirty = 0;
  render::ResolveToFrontBuffer(1.0f);
  render::SetUsingFloatingPointDepthBuffer(0);
  if (holdFrame != 0) {
    render::renderDeviceHoldFrame();
  }
  render::SynchronizeToPresentationInterval();
  render::SwapFrontBuffer();
  if (holdFrame == 0) {
    workspace->frontBufferIndex ^= 1;
  }
  cam::camMainDisableMode(kCamModeViewport, render::renderGetDevice());
}
DETIP_NATIVE(sub_8229B610, videoMainAfterRender);

// videoMainSetXDKScreenSaver(on): the console's screen saver allowed or held off (XEnableScreenSaver): the system's.
void videoMainSetXDKScreenSaver(uint32_t on) {
  platform::SetScreenSaverEnabled(on != 0);
}
DETIP_NATIVE(sub_82B0A9A8, videoMainSetXDKScreenSaver);

// The video settings the game reads inline: the back buffer's width (+180) and height (+184) and whether the output is
// wide (+328). The size is the frame's as it is now (the window's drawable size), the params' before there is one; the
// output is always wide (kWide).
int32_t videoSettingsGetWidth() {
  const uint32_t width = render::renderDevicePixelWidth();
  return static_cast<int32_t>(width != 0 ? width : videoMainGetWorkspace()->params.width);
}

int32_t videoSettingsGetHeight() {
  const uint32_t height = render::renderDevicePixelHeight();
  return static_cast<int32_t>(height != 0 ? height : videoMainGetWorkspace()->params.height);
}

uint32_t videoSettingsGetWidescreen() {
  return kWide ? 1 : 0;
}

// Me_144.wideScreen (0x83A561F0) is the same word as the settings' +328.
uint32_t videoMainGetWideScreen() {
  return videoSettingsGetWidescreen();
}

int32_t* videoMainGetLoadingScreenUsers() {
  return &videoMainGetWorkspace()->frontBufferUsers;
}

uint32_t* videoMainGetLoadingScreenLastTick() {
  return &videoMainGetWorkspace()->loadingScreenLastTick;
}

}  // namespace detip::native::video

namespace detip::native::render {

// The front buffer's users are the loading screen's (both 0x83A5618C): a border that takes the front buffer is what the
// loading screen draws until it lets go. The two words after it are the tick the screen was last drawn at and one the
// first user clears with it.
int32_t* renderGetFrontBufferUsers() {
  return &video::videoMainGetWorkspace()->frontBufferUsers;
}

// The users as the speech bubble names them: nothing may show over the game while there are any.
int32_t renderGetFrontBufferBusy() {
  return video::videoMainGetWorkspace()->frontBufferUsers;
}

uint32_t* renderGetFrontBufferWord232() {
  return &video::videoMainGetWorkspace()->loadingScreenLastTick;
}

uint32_t* renderGetFrontBufferWord236() {
  return &video::videoMainGetWorkspace()->unknown_0EC;
}

}  // namespace detip::native::render

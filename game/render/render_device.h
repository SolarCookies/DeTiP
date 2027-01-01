#pragma once

// render device, native: the game's way to the renderer (docs/native_renderer.md 3.14, 5). On the console the game made
// a Direct3D device in meVideoInit (Direct3D_CreateDevice, the device at *0x83DBD520) and every module drew by setting
// state on it. Natively the window comes from the platform layer and the device and swap chain are the renderer's own
// (render::Renderer, render); the game keeps a small device record of its own, the handle its code passes
// around, which holds only what the game itself reads and writes in it. Nothing here pushes Direct3D's model into the
// renderer: a call the game made on its device either becomes the renderer's (a frame, a gamma ramp, an installed
// texture) or is kept as game data the passes read later (the viewport), or does nothing because the renderer has no
// such state (shader tables, render states, EDRAM tiling).
//
// The functions the game calls by their own names (renderGetDevice, D3DDeviceGetOwnerThread, the loading screen's
// device calls and the rest) are declared again here as the pending headers declare them, with the same signatures;
// the ones below them marked "native only" are this module's own, for the video module, the asset loaders and the
// program.
//
// Threads: the device is made, its frames begun and handed over, and the window's events pumped on the game's main
// thread, which made the window. The installed texture calls may come from any thread.

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "game/cam/cam_main_viewport_pending.h"
#include "game/render/render_device_draw.h"
#include "game/render/render_hud.h"
#include "game/render/render_size.h"
#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::gpu {

// The pixel shader float constants a Direct3D device holds (c0 to c255), and its user clip planes.
inline constexpr uint32_t kPixelShaderConstants = 256;
inline constexpr uint32_t kUserClipPlanes = 6;

// The render device as the game's code holds it. On the guest a D3DDevice of the XDK (0x2B00 bytes and more); the game
// itself only ever touched its owner thread word (+0x2A88, written as each thread takes the device to draw) and passed
// the pointer on. Natively that word, and the viewport the game last set, which a pass's View reads.
struct D3DDevice {
  uint32_t ownerThread = 0;            // +0x2A88 the thread that draws with it next (D3DDeviceGetOwnerThread)
  render::renderViewport_s viewport{};  // D3DDevice_SetViewport's last viewport, in pixels of the frame's targets
  // Native: a render job's recording device (rendermanagerGetJobDevice) records into this command buffer between
  // D3DDevice_BeginCommandBuffer and EndCommandBuffer (game/render/render_command_buffer.h); 0 for the main device.
  uint32_t recording = 0;
  // The alpha to mask set for the next model drawn (RB_COLORCONTROL bit 4 and its offsets byte): 0 off, else
  // models::kAlphaToMaskOn and the offsets. The model's draw takes it.
  uint32_t alphaToMask = 0;
  // Native: while the device draws into a render texture (renderDeviceBeginOffscreen), the command buffer its offscreen
  // pass records into, and the one it recorded into before, put back by renderDeviceEndOffscreen.
  uint32_t offscreen = 0;
  uint32_t offscreenSaved = 0;
  // The pixel shader float constants the game writes into the device inline (the labels' tints, c0 and c1, at +6016 on
  // the guest), which the next screen space draw takes (game/draw/draw_offscreen_texture.cpp).
  ml::mlVec4 pixelShaderConstants[kPixelShaderConstants] = {};
  // The user clip planes in clip space and the ones switched on, a bit each (D3DDevice +10272 and the clip control
  // word), which the models the device draws take (scenegraph_render.cpp).
  ml::mlVec4 userClipPlanes[kUserClipPlanes] = {};
  uint32_t userClipPlanesEnabled = 0;
  // The Z mode the game last set (drawCommonSetZMode, 1 after drawCommonResetStateNoBlock), which the draws the game
  // makes inline on the device take: the particles' (game/render/render_effects.h).
  uint32_t zMode = 1;
  // What the game set for the draws it makes by hand, and the vertices it is writing (render_device_draw.h).
  render::renderDeviceDrawState_s draw;
};

}  // namespace detip::native::gpu

namespace detip::native::render {

// renderGetDevice(): the render device (*0x83DBD520), null until meVideoInit makes it.
gpu::D3DDevice* renderGetDevice();

// D3DDevice_BlockUntilIdle(device) (sub_82669038) and D3DDevice_BlockOnFence(device, fence) (sub_82668C98): the console
// waited for the GPU before freeing what it drew with (a scene's targets, a killed model's query) and for an occlusion
// query's fence. Natively there is nothing to wait for: the renderer keeps every resource alive while the frames in
// flight use it and takes releases from any thread (render/rhi/rhi.h), and no occlusion query is made. Both return at
// once. WaitIdle() is the same wait on the game's device, as the game's callers make it.
void renderDeviceBlockUntilIdle(gpu::D3DDevice* device);
void renderDeviceBlockOnFence(gpu::D3DDevice* device, uint32_t fence);
void WaitIdle();

// renderGetDeviceSlot(): the word at 0x83DBD51C, which videoMainInit reads to tell whether a device was given to it;
// nothing in the game writes it, so it is always null.
gpu::D3DDevice* renderGetDeviceSlot();

// The back buffer's size in pixels: the window's drawable size.
int32_t renderGetBackBufferWidth();
int32_t renderGetBackBufferHeight();

// D3DDevice_SetGammaRamp(device, flags, ramp): the display's gamma ramp, 256 red, then green, then blue entries in 0 to
// 65535; the renderer's present applies it.
void renderDeviceSetGammaRamp(gpu::D3DDevice* device, uint32_t flags, const uint16_t* ramp);

// D3DDevice_SetViewport(device, viewport): kept on the device for the passes' View.
void renderDeviceSetViewport(gpu::D3DDevice* device, const renderViewport_s* viewport);

// drawVertexShaderDx9Init, drawVertexDeclarationDx9Init and drawPixelShaderDx9Init: the game's shader and vertex
// declaration tables made on the device. The renderer makes its own pipelines at first use, so nothing is made.
void drawVertexShaderDx9Init();
void drawVertexDeclarationDx9Init();
void drawPixelShaderDx9Init();

// drawOffscreenInit() (sub_82204560): the shared screen targets made once (the scene colour copies, the scene depth,
// the screen mask, the downsample chain, the reflection, the small offscreen surfaces). They are the renderer's named
// targets, made with the frame at its size, so nothing is made.
void drawOffscreenInit();

// The loading screen's device calls (video_main_ida.h): the post colour target made current, cleared, the full screen
// viewport, the floating point depth flag, the UI's depth state, the resolve into the front buffer, the wait for the
// presentation interval and the swap. Natively the UI pass draws into kPost and the frame script resolves kPost into
// kFront, so only the viewport, the flag and the swap do anything: the swap hands the game's frame to the renderer.
void SetPostColourRenderTarget();
void ClearTarget(uint32_t flags, const float* colour, float depth, uint32_t stencil);
void SetFullScreenViewport();
void SetUsingFloatingPointDepthBuffer(uint32_t on);
void ResetDepthStateForUi();
void ResolveToFrontBuffer(float clearDepth);
void SynchronizeToPresentationInterval();
void SwapFrontBuffer();

// Native only. A window size the program asks for at a second of the run (a test resizing or dragging the window
// unattended).
struct RenderDeviceResize {
  uint32_t second = 0;  // counted from renderDeviceConfigure, which the program calls as it starts
  uint32_t width = 0;   // the window's new size, in window coordinates
  uint32_t height = 0;
};

// Native only. What the device is started with; set by the program before the game starts.
struct RenderDeviceOptions {
  bool validation = false;  // the graphics API's debug and validation layers, their messages logged
  rhi::Driver driver = rhi::Driver::kAuto;  // the graphics API the renderer's backend runs on, where it has a choice
  bool vsync = true;
  uint32_t frameLimit = 0;  // the most frames a second a window on screen shows (the Frame Rate Limit), 0 for no limit
  bool hidden = false;  // the window is made hidden and stays so; frames run and are presented, paced at 60 a second
  bool fullscreen = false;  // the window fills its display (never while hidden)
  RenderHudOptions hud;  // the program's own display over the frame (render_hud.h)
  uint32_t windowWidth = 0;   // the window's starting size in window coordinates; 0 for the game's present parameters'
  uint32_t windowHeight = 0;
  std::vector<RenderDeviceResize> resizes;  // in the order of their seconds
  // The window's edge dragged to each size over kDragSeconds (render_device.cpp), inside a size loop run the way the
  // system's is (platform::Window::Drag), so the live resize runs unattended; in the order of their seconds.
  std::vector<RenderDeviceResize> drags;
};
void renderDeviceConfigure(const RenderDeviceOptions& options);

// Native only. "<width>x<height>" read as a size, false when it does not read as two numbers above 0 (the program's
// --window). And "<second>:<width>x<height>,..." read as resizes (--resize, --drag).
bool renderDeviceParseSize(std::string_view text, uint32_t* width, uint32_t* height);
bool renderDeviceParseResizes(std::string_view text, std::vector<RenderDeviceResize>* resizes);

// Native only. The device made, once (meVideoInit's Direct3D_CreateDevice): the platform's window of `width` by `height`
// (window coordinates), the renderer started on it with the install the platform's content root is in. A later call
// (the video set up again) keeps both and gives the same device. Null (logged) when the window or the renderer cannot
// start.
gpu::D3DDevice* renderDeviceCreate(uint32_t width, uint32_t height);

// Native only. The renderer stopped and the window closed, at the program's end.
void renderDeviceShutdown();

// Native only. The PC settings' changes (game/settings/settings.h), on the window's thread: the window's size in window
// coordinates (its size out of fullscreen while it is fullscreen), fullscreen on or off (a hidden window stays as it
// is), v-sync, and the Frame Rate Limit (0 for none; a hidden window is never limited). Before the device is made they
// change only the options it is made with.
void renderDeviceSetWindowSize(uint32_t width, uint32_t height);
void renderDeviceSetFullscreen(bool fullscreen);
void renderDeviceSetVsync(bool vsync);
void renderDeviceSetFrameLimit(uint32_t framesPerSecond);

// Native only. The PC settings' Resolution, Aspect Ratio and Aspect Letterbox (render_size.h), on the game's thread: the
// frame follows them at the next frame's pump (a replay's at the same frame its recording's did). Before the device is
// made it changes only the options it is made with.
void renderDeviceSetRenderSize(const RenderSizeSetting& size);

// Native only. The graphics options of the PC settings' Performance page (docs/native_settings.md): work the renderer may
// leave out on a slower PC. Each skips only GPU work and the CPU work that feeds it; the game's own code runs the same
// either way, so nothing the game sees (and no replay) changes. Set on the game's thread, read on any (the render jobs).
//   fur physics: the fur's physics prepass on GPU compute; off, fur stands along its normals, as on OpenGL 3.3.
//   membrane motion: the vertices the membranes move (cloth, hats, water) drawn as they move; off, the model's own.
//   screen effects: the screen blur and the heat haze, ripple and splash distortions; off, the frame is drawn without.
void renderDeviceSetFurPhysics(bool on);
void renderDeviceSetMembraneMotion(bool on);
void renderDeviceSetScreenEffects(bool on);
bool renderDeviceFurPhysics();
bool renderDeviceMembraneMotion();
bool renderDeviceScreenEffects();

// Native only. Whether the device made runs compute work (the fur physics prepass): false before it is made and on the
// OpenGL 3.3 tier, where fur never has its physics.
bool renderDeviceHasCompute();

// Native only. The Renderer option of the Performance page (docs/native_deferred.md 4): the opaque pass drawn forward
// (the default, the game's own way) or the deferred way, applied from the next frame. Only the GPU's work changes, so
// nothing the game sees does. Any thread. Available on Direct3D 12, Vulkan and Metal, not the OpenGL tiers, and false
// before the device is made. The flip is a test of the switch: the path turned every `frames` frames (0 off).
void renderDeviceSetDeferred(bool on);
void renderDeviceSetDeferredFlip(uint32_t frames);
bool renderDeviceDeferredAvailable();

// Native only. Ray tracing (docs/native_sdl_raytracing.md): the scene's acceleration structures built for the frames
// drawn the deferred way, which the ray traced options read. Only the GPU's work changes. Set before the device is made,
// it also says whether the device is asked for ray queries (on Vulkan that raises it to Vulkan 1.2), so a change takes
// hold from the next start; set after, it only turns the structures on or off on a device that has them. Any thread.
// Available: the device was asked and has ray queries in hardware (false before it is made). Asked: it was asked.
void renderDeviceSetRayTracing(bool on);
bool renderDeviceRayTracingAvailable();
bool renderDeviceRayQueriesAsked();

// Native only. The frame's size in pixels (render_size.h: today the window's drawable size), which the game's video
// settings answer with and the frame's targets are made at. It follows the window at most 30 times a second
// (kResizeInterval in render_device.cpp), so a window being dragged does not remake the targets every frame;
// a minimised window keeps the size it had. Before the first frame, the size the window was made at.
uint32_t renderDevicePixelWidth();
uint32_t renderDevicePixelHeight();

// Native only. The display's aspect (the picture's width over its height: the window's, unless the Aspect Ratio or the
// Resolution sets another) and the shape of one of the frame's pixels on it (1 while the frame keeps the picture's
// shape), for the camera's projection.
float renderDeviceDisplayAspect();
float renderDevicePixelAspect();

// Native only. Where the picture is shown in the window, in shares of the window's size: its left, top, width and
// height (0, 0, 1, 1 unless Aspect Letterbox puts black bars round it). The mouse is mapped through it onto the picture.
struct RenderPictureRect {
  float left = 0.0f;
  float top = 0.0f;
  float width = 1.0f;
  float height = 1.0f;
};
RenderPictureRect renderDevicePictureRect();

// Native only. The game's frame: begun by videoMainBeginTiling, with the clear colour of the scene (red, green, blue in
// 0 to 1); handed to the renderer and presented by the swap. Beginning a frame while one is open hands the open one
// over first (the boot begins one and never swaps it). A hand over pumps the platform's events once, unless the main
// loop pumped them since the last hand over (renderDevicePumpEvents).
void renderDeviceBeginFrame(const float clearColour[3]);
void renderDeviceEndFrame();

// Native only. The open frame given up, if there is one: while the loading screen is up it is presented in the game's
// place, and what the game drew of its own frame is never shown.
void renderDeviceDropFrame();

// Native only. The open frame held back: it is handed over like any other, but the last one's picture is presented in its
// place (videoMainAfterRender).
void renderDeviceHoldFrame();

// Native only. A frame of the main loop, which renderDevicePumpEvents runs while the system holds its pump. Returns false
// once the main loop has ended.
using RenderDeviceFrame = bool (*)(void* user);

// Native only. The window's events taken once by the game's main loop at the start of each frame, before the pads are
// read, and a new drawable size handed to the renderer. The swap that follows does not take them again, so the frame's
// input is one set of events; a second swap within the same frame (a loading screen drawn while a load holds it) does,
// so the window stays responsive. False once the player asked to quit (the window closed).
//
// The live resize: while the player drags the window's edge or title bar, the system's own loop holds the pump until
// the mouse is let go. Given `frame` (the main loop's, called between two of its frames), the pump runs it from inside
// that loop at each tick of the loop's timer, the events the loop queued taken first as the main loop takes them, until
// the loop ends or a frame returns false; so the game goes on and draws at the window's size as it changes, the frame's
// size following at most 30 times a second as ever. Without one (the boot's waits) the last frame is shown again at
// each new size instead.
bool renderDevicePumpEvents(RenderDeviceFrame frame = nullptr, void* user = nullptr);

// Native only. The installed textures as the renderer names them (render::InstalledTextures): a texture's id by its
// aid, else by its name (a model's private textures have no aid of their own); none before the device runs or for a
// texture the install does not have. Then its upload ahead of its first draw (when its asset loads) and its release
// (when its asset closes), done by the render thread with the next frame. Any thread.
TextureId renderFindInstalledTexture(Aid aid, std::string_view name);
void renderLoadInstalledTexture(TextureId texture);
void renderReleaseInstalledTexture(TextureId texture);

// Native only. An installed texture's size in texels; false for none, or before the device runs. Any thread.
bool renderInstalledTextureSize(TextureId texture, uint32_t* width, uint32_t* height);

// Native only. Texels of an installed B8G8R8A8 texture's first frame and level read from its file, for the game's code
// that reads a texture as a table (the weather's hourly colours): `count` of row `row`, as the console's words (alpha
// in the high byte, then red, green, blue). False for a texture that is not there, of another format, or smaller.
bool renderReadInstalledTexels(TextureId texture, uint32_t row, uint32_t count, uint32_t* texels);

// Native only. The renderer the device stands on, null before the device runs: the model draws reach its material
// table and its geometry buffers through it (game/scenegraph/scenegraph_render.cpp).
class Renderer;
Renderer* renderDeviceRenderer();

// Native only. Records added to a pass of the game's open frame, with the pass's view (a job's command buffer run by the
// game thread, render_command_buffer.h). Without an open frame they wait for the next one to begin.
class Work;
void renderDeviceAddToFrame(PassId pass, const View& view, const std::vector<std::shared_ptr<const Work>>& works);

// Native only. Records that do not read the pass's view (screen space draws) added to a pass of the game's open frame,
// its view left as it is. Without an open frame they are dropped: they were drawn for the frame being built.
void renderDeviceJoinFrame(PassId pass, const std::vector<std::shared_ptr<const Work>>& works);

// Native only. Records added to an offscreen pass of the game's open frame (render_frame.h, Offscreen), drawn ahead of its
// script; without an open frame they wait for the next one, as above.
struct Offscreen;
void renderDeviceAddOffscreenToFrame(const Offscreen& target, const View& view, const std::vector<std::shared_ptr<const Work>>& works);

// Native only. A texture the GPU draws into for the game (textures/render_textures.h): made with the next frame, kept
// until released. None before the device runs. Any thread.
struct RenderTextureDesc;
TextureId renderDeviceCreateRenderTexture(const RenderTextureDesc& desc);
void renderDeviceReleaseRenderTexture(TextureId texture);
// Native only. What a render texture was made as; false for any other texture, or before the device runs.
bool renderDeviceDescribeRenderTexture(TextureId texture, RenderTextureDesc* desc);

// D3DDevice_CreateTexture of a texture the game draws into (support_pinata_label_pending.h): a render texture of width
// by height, A8R8G8B8 (the only format the game draws into this way). And D3DResource_Release of a texture by id
// (garden_pending.h, scene_main_pending.h): a render texture let go; the installed textures go with their assets.
TextureId CreateGameTexture(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool, uint32_t type);
void Release(TextureId texture);

// A buffer the game made in the renderer's buffers (the race's ground grid) let go.
void Release(BufferId buffer);

// The device's user clip plane `index` (clip space) and the planes switched on by mask (draw_pending.h): kept on the
// device for the model draws that follow.
void renderDeviceSetUserClipPlane(gpu::D3DDevice* device, uint32_t index, const ml::mlVec4* plane);
void renderDeviceSetUserClipPlanesEnabled(gpu::D3DDevice* device, uint32_t mask);

}  // namespace detip::native::render

namespace detip::native::gpu {

// D3DDeviceGetOwnerThread(device): the device's owner thread word, read and written inline by the game.
uint32_t* D3DDeviceGetOwnerThread(D3DDevice* device);

}  // namespace detip::native::gpu

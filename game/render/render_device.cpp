// render device, native: the game's device record on top of the renderer, the window it draws into, and the device
// calls the boot makes up to the first loads (render_device.h says what each became).

#include "game/render/render_device.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>
#include <optional>
#include <string>

#include "assets/asset_made_store.h"
#include "core/frame_stats.h"
#include "core/native.h"
#include "core/profile.h"
#include "core/quick_exit.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/debug/debug_pointers.h"
#include "game/render/render_frame_pace.h"
#include "game/render/render_movie.h"
#include "game/render/render_screenshots.h"
#include "game/render/render_window_surface.h"
#include "game/replay/replay.h"
#include "game/settings/settings.h"
#include "game/video/video.h"
#include "platform/platform.h"
#include "render/frame/frame_present.h"
#include "render/render_log.h"
#include "render/renderer.h"
#include "render/textures/dds_image.h"

namespace detip::native::render {

namespace {

constexpr const char* kWindowTitle = "DeTiP";

// The shortest time between two sizes the frame follows: a resize remakes every target and waits for the GPU to let go
// of the swapchain, so a window whose size changes every frame is followed at most 30 times a second (the swapchain's
// image is stretched to the window between them), and the last size it takes is always followed. A live resize keeps
// to the same interval, whether its frames are the game's or the last one shown again.
constexpr std::chrono::milliseconds kResizeInterval{33};

// How long a test drag (--drag) takes to reach its size.
constexpr uint32_t kDragSeconds = 3;

// The renderer's log lines into the platform's log.
void RenderLogToPlatform(LogLevel level, std::string_view text) {
  const platform::LogLevel platformLevel = level == LogLevel::kError ? platform::LogLevel::kError : level == LogLevel::kWarn ? platform::LogLevel::kWarn : platform::LogLevel::kInfo;
  platform::LogWrite(platformLevel, std::string("render: ") + std::string(text));
}

// Everything the device stands on. Made on first use and never destroyed: renderDeviceShutdown stops the renderer on a
// normal exit, and on quick_exit (the asset service's stop) too, so the GPU's objects are let go before the process
// ends (the debug layer reports every one still alive otherwise).
struct DeviceState {
  RenderDeviceOptions options;
  platform::Window window;
  std::unique_ptr<WindowSurface> surface;
  Renderer renderer;
  gpu::D3DDevice device;
  std::atomic<bool> started{false};
  Frame* frame = nullptr;  // the game's open frame, between videoMainBeginTiling and the swap
  // The sizes of the frame begun last and of the one begun before it (renderDeviceBeginFrame), for FitToFrame.
  uint32_t frameWidth = 0, frameHeight = 0;
  uint32_t previousWidth = 0, previousHeight = 0;
  uint64_t frames = 0;     // frames handed to the renderer
  FramePace pace;  // the frames kept to the Frame Rate Limit, or a hidden window's to 60 a second (FrameRate)
  // The main loop took the window's events since the last hand over. Atomic: while a boot movie presents from its own
  // thread, the game's thread takes the events (anim_table_ida.cpp's wait for the movie thread).
  std::atomic<bool> eventsTaken{false};
  std::thread::id windowThread;  // the thread that made the window, the only one that may take its events
  // Records run into the device before the frame they belong to begins (the screen mask's, run by the pre tiling draw
  // ahead of videoMainBeginTiling), added to it when it begins. On the console they went into the device's ring the
  // same way.
  struct Early {
    PassId pass;
    std::optional<Offscreen> offscreen;  // an offscreen pass's target, in place of the pass
    View view;
    std::vector<std::shared_ptr<const Work>> works;
  };
  std::vector<Early> early;
  // The frame's size and the display's shape (render_size.h), written on the game's thread as the window's size is
  // taken and read by the game's code on any thread.
  std::atomic<uint32_t> width{0}, height{0};
  std::atomic<float> displayAspect{16.0f / 9.0f}, pixelAspect{1.0f}, shownAspect{16.0f / 9.0f};
  // Where the present shows the picture in the window, in shares of its size (renderDevicePictureRect).
  std::atomic<float> pictureLeft{0.0f}, pictureTop{0.0f}, pictureWidth{1.0f}, pictureHeight{1.0f};
  // The Resolution, Aspect Ratio and Aspect Letterbox the frame follows (the window's thread once the device is made),
  // and a change of them the game's thread asked for, taken at the next frame's pump.
  RenderSizeSetting size;
  std::mutex pendingSizeMutex;
  std::optional<RenderSizeSetting> pendingSize;
  // The window's thread only (PumpWindow and FollowLiveResize, which runs inside its PumpEvents). A window size not yet
  // followed (0 by 0 for none), the window size the game's frame last followed, and when the swapchain last followed
  // one (the game's frame or a live resize).
  uint32_t pendingWidth = 0, pendingHeight = 0;
  uint32_t followedWidth = 0, followedHeight = 0;
  std::chrono::steady_clock::time_point lastFollowed{};
  // The window's thread only. The main loop's frame while renderDevicePumpEvents holds the pump for it (null when the
  // pump is not between two frames, or a frame run inside it ended the loop), whether one is running from inside the
  // live resize, and how many ran in the live resize under way.
  RenderDeviceFrame liveFrame = nullptr;
  void* liveFrameUser = nullptr;
  bool inLiveFrame = false;
  uint32_t liveFrames = 0;
  // The program's start (renderDeviceConfigure), which the resizes' seconds count from, and the next resize and drag to
  // make.
  std::chrono::steady_clock::time_point configured = std::chrono::steady_clock::now();
  size_t nextResize = 0;
  size_t nextDrag = 0;
};

// Ray tracing as it was set before the device was made: whether the device is asked for ray queries.
std::atomic<bool> gRayQueriesAsked{false};

DeviceState& State() {
  static DeviceState* const state = new DeviceState();
  return *state;
}

// The window's drawable size made the frame's (render_size.h) and handed to the renderer's surface, whose swapchain
// follows it at the next present.
void FollowWindow(DeviceState& state, uint32_t width, uint32_t height) {
  const RenderSize size = RenderSizeFor(width, height, state.size);
  state.surface->Update(width, height);
  state.followedWidth = width;
  state.followedHeight = height;
  state.width.store(size.width, std::memory_order_relaxed);
  state.height.store(size.height, std::memory_order_relaxed);
  state.displayAspect.store(size.display_aspect, std::memory_order_relaxed);
  state.pixelAspect.store(size.pixel_aspect(), std::memory_order_relaxed);
  state.shownAspect.store(size.shown_aspect, std::memory_order_relaxed);
  // As the present fits the frame (frame_present.h): centred, at the shape it is shown at.
  const std::array<float, 2> scale = frame::PresentFitScale(size.width, size.height, width, height, size.shown_aspect);
  state.pictureLeft.store((1.0f - scale[0]) * 0.5f, std::memory_order_relaxed);
  state.pictureTop.store((1.0f - scale[1]) * 0.5f, std::memory_order_relaxed);
  state.pictureWidth.store(scale[0], std::memory_order_relaxed);
  state.pictureHeight.store(scale[1], std::memory_order_relaxed);
}

// A change of Resolution, Aspect Ratio or Aspect Letterbox the game's thread asked for (renderDeviceSetRenderSize),
// followed at a frame's pump at the window's size the frame last followed.
void FollowPendingRenderSize(DeviceState& state) {
  std::optional<RenderSizeSetting> pending;
  {
    std::lock_guard lock(state.pendingSizeMutex);
    pending.swap(state.pendingSize);
  }
  if (!pending || *pending == state.size) {
    return;
  }
  state.size = *pending;
  if (state.followedWidth != 0 && state.followedHeight != 0) {
    const RenderSize size = RenderSizeFor(state.followedWidth, state.followedHeight, state.size);
    platform::LogInfo("render: the frame is drawn at {} by {} pixels, shown at {:.3f} wide to 1 high ({})", size.width, size.height, size.shown_aspect, state.size.letterbox ? "letterboxed" : "stretched");
    FollowWindow(state, state.followedWidth, state.followedHeight);
  }
}

// The program's resizes and drags whose second has come, asked of the window (a size event, or the drag's size loop,
// comes with the next pump).
void RunScheduledResizes(DeviceState& state) {
  const std::vector<RenderDeviceResize>& resizes = state.options.resizes;
  const std::vector<RenderDeviceResize>& drags = state.options.drags;
  const auto elapsed = std::chrono::steady_clock::now() - state.configured;
  while (state.nextResize < resizes.size() && elapsed >= std::chrono::seconds(resizes[state.nextResize].second)) {
    const RenderDeviceResize& resize = resizes[state.nextResize++];
    platform::LogInfo("render: the window is resized to {} by {} (--resize)", resize.width, resize.height);
    state.window.SetSize(resize.width, resize.height);
  }
  while (state.nextDrag < drags.size() && elapsed >= std::chrono::seconds(drags[state.nextDrag].second)) {
    const RenderDeviceResize& drag = drags[state.nextDrag++];
    platform::LogInfo("render: the window is dragged to {} by {} over {} s (--drag)", drag.width, drag.height, kDragSeconds);
    state.window.Drag(drag.width, drag.height, kDragSeconds * 1000);
  }
}

// What a pump is to the game's frames: a frame's own (the main loop's between two frames, or a live resize's), one of
// the boot's, or one in the middle of a frame (a loading screen's swap).
enum class Pump : uint8_t { kFrame, kBoot, kInside };

// A new drawable size (not empty: a minimised window keeps its frame) followed at once, or when kResizeInterval has gone
// by since the last one followed.
void FollowPendingSize(DeviceState& state) {
  const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
  uint32_t width = 0, height = 0;
  if (state.window.TakeResize(width, height) && width != 0 && height != 0) {
    state.pendingWidth = width;
    state.pendingHeight = height;
  }
  if (state.pendingWidth != 0 && now - state.lastFollowed >= kResizeInterval) {
    if (state.pendingWidth != state.followedWidth || state.pendingHeight != state.followedHeight) {
      platform::LogInfo("render: the frame follows the window, {} by {} pixels{}", state.pendingWidth, state.pendingHeight, state.inLiveFrame ? " (live resize, the game's frame)" : "");
    }
    FollowWindow(state, state.pendingWidth, state.pendingHeight);
    state.pendingWidth = state.pendingHeight = 0;
    state.lastFollowed = now;
  }
}

// The window's events taken once and its size followed (FollowPendingSize). Called from inside a live resize (its
// frames, RunLiveFrame) the platform takes only the events the system's loop queued. After a live resize this is where
// the game's frame takes the window's final size.
//
// Native only, a recorded or replayed run (game/replay/replay.h): once its frames run, a pump in the middle of a frame
// leaves the frame's input and size as they are (platform::PumpKind::kService), and a frame's pump hands the frame's
// input, length and size to the replay, which records them or, playing back, puts the recorded ones in place: the frame
// then follows the size its recording had, whatever the window's.
void PumpWindow(DeviceState& state, Pump pump) {
  if (state.started.load()) {
    RunScheduledResizes(state);
  }
  const bool inside = pump == Pump::kInside && replay::replayFramesStarted();
  platform::PumpEvents(inside ? platform::PumpKind::kService : platform::PumpKind::kFrame);
  if (!state.started.load() || inside) {
    return;
  }
  const bool frame = pump == Pump::kFrame;
  if (!(frame && replay::replayPlaying())) {
    FollowPendingSize(state);
  }
  if (!frame) {
    return;
  }
  replay::replayWindowSize_s size{state.followedWidth, state.followedHeight};
  replay::replayFramePump(size);
  if (size.width != 0 && size.height != 0 && (size.width != state.followedWidth || size.height != state.followedHeight)) {
    platform::LogInfo("render: the frame follows the recording's window, {} by {} pixels", size.width, size.height);
    FollowWindow(state, size.width, size.height);
  }
  FollowPendingRenderSize(state);
}

// One frame of the main loop run from inside the live resize, as the main loop runs it: the window's events taken
// first (only those the system's loop queued, the window's new sizes among them), then the frame. The pump it runs
// inside was called between two frames, so nothing of the game's is half done; a frame cannot start inside another, as
// only the system's loop calls this and the frame itself never runs that loop.
void RunLiveFrame(DeviceState& state) {
  if (state.liveFrames++ == 0) {
    platform::LogInfo("render: a live resize holds the main loop's pump; the game's frames run inside it");
  }
  state.inLiveFrame = true;
  PumpWindow(state, Pump::kFrame);
  state.eventsTaken.store(true);
  const bool running = state.liveFrame(state.liveFrameUser);
  state.inLiveFrame = false;
  if (!running) {
    state.liveFrame = nullptr;  // the main loop has ended: no more frames, and the main loop sees it once the pump returns
  }
}

// A live resize (platform_window.h): the system's own size loop runs inside a PumpEvents of the game's, which does not
// return until the drag ends, and this is called from inside that loop at each tick of its timer, on the window's
// thread. When the pump was the main loop's own between two frames (renderDevicePumpEvents given the frame), the game's
// frame runs here, at the window's size as it changes. Any other pump is held in the middle of something (the boot's
// waits, a loading screen's swap in the middle of a frame), so the game is not entered and its size is left alone:
// PumpWindow follows the final size once the loop ends. Meanwhile the swapchain follows the window at most every
// kResizeInterval, and the renderer shows the last frame again at the new size, shaped as it was drawn, with the
// frame's targets made at the size the game will draw. The timer ticks at the system's timer resolution (about 15.6 ms
// on Windows), so a follow comes at the first tick past its time; each next time counts from when the last was due
// rather than when it came, which keeps a steady drag at 30 a second instead of every third tick.
void FollowLiveResize(uint32_t width, uint32_t height, void* user) {
  DeviceState& state = *static_cast<DeviceState*>(user);
  if (!state.started.load() || state.inLiveFrame) {
    return;
  }
  if (state.liveFrame != nullptr && !platform::QuitRequested()) {
    RunLiveFrame(state);
    return;
  }
  const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
  const std::chrono::steady_clock::time_point due = state.lastFollowed + kResizeInterval;
  const SurfaceSize shown = state.surface->PixelSize();
  if ((width == shown.width && height == shown.height) || now < due) {
    return;
  }
  platform::LogInfo("render: the frame follows the window, {} by {} pixels (live resize, the last frame shown again)", width, height);
  const RenderSize size = RenderSizeFor(width, height, state.size);
  state.surface->Update(width, height);
  // Letterboxed, the last frame keeps the shape it was drawn at; stretched, it fills the window's new shape.
  state.renderer.PresentAgain(size.width, size.height, state.size.letterbox ? 0.0f : size.shown_aspect);
  state.lastFollowed = now - due < kResizeInterval ? due : now;
}

// The render jobs run a tick behind: rendermanagerSystemCommonExecuteAndSpawn runs into the frame the job the tick
// before captured, so on the first frame after the frame's size changed, their views still cover the whole of the frame
// before, and the strip they leave at a growing edge shows the clear colour (a strip the width of each follow, every
// other frame of a drag). A view covering exactly the whole of the frame before is fitted to the whole of this one; its
// projection is a tick old anyway, so the picture is stretched by the follow's step for one frame. Views of anything
// else (the UI's, the 2.5D sprites' viewports set this frame) are left alone.
View FitToFrame(const DeviceState& state, const View& view) {
  const bool resized = state.frameWidth != state.previousWidth || state.frameHeight != state.previousHeight;
  const Viewport& viewport = view.viewport;
  if (!resized || viewport.x != 0.0f || viewport.y != 0.0f || viewport.width != float(state.previousWidth) || viewport.height != float(state.previousHeight)) {
    return view;
  }
  View fitted = view;
  fitted.viewport.width = float(state.frameWidth);
  fitted.viewport.height = float(state.frameHeight);
  return fitted;
}

// One "<width>x<height>" at the start of `text`, the rest left in it.
bool ParseSizeFront(std::string_view& text, uint32_t* width, uint32_t* height) {
  const char* const end = text.data() + text.size();
  const std::from_chars_result w = std::from_chars(text.data(), end, *width);
  if (w.ec != std::errc{} || w.ptr == end || (*w.ptr != 'x' && *w.ptr != 'X')) {
    return false;
  }
  const std::from_chars_result h = std::from_chars(w.ptr + 1, end, *height);
  if (h.ec != std::errc{} || *width == 0 || *height == 0) {
    return false;
  }
  text.remove_prefix(static_cast<size_t>(h.ptr - text.data()));
  return true;
}

// The rate the main loop's frames are kept to, 0 for none: a hidden window with v-sync on is kept to 60 a second, as its
// present does not wait for a display; a window on screen to the Frame Rate Limit, when it has one (a hidden window's
// run is a test's and is never limited, so a settings file copied from a player's PC times no test differently).
uint32_t FrameRate(const DeviceState& state) {
  constexpr uint32_t kHiddenFrameRate = 60;
  if (state.options.hidden) {
    return state.options.vsync ? kHiddenFrameRate : 0;
  }
  return state.options.frameLimit;
}

// The folder holding content/: the renderer reads content/textures.csv and the DDS files under it.
std::filesystem::path InstallFolder() {
  std::filesystem::path content = platform::ContentRoot();
  if (!content.has_filename()) {
    content = content.parent_path();  // a root given with a trailing separator
  }
  return content.parent_path();
}

// The textures made for mods (assets/asset_made.h), which the renderer finds as it finds the installed ones.
std::vector<TextureInfo> MadeTextures() {
  std::vector<TextureInfo> made;
  for (const assets::MadePicture& picture : assets::MadePictures()) {
    made.push_back({.name = picture.name, .aid = picture.aid, .owner = {}, .file = {}, .format = rhi::Format::kBGRA8, .width = picture.width, .height = picture.height, .levels = picture.levels, .swizzle = {}, .made = picture.dds.Shared()});
  }
  return made;
}

// What the player is told about the device the renderer chose (the compatibility renderer's warning, rhi.h
// DeviceNotice), with the drivers tried before it: always logged, and shown in a box unless the window is hidden or
// the player has asked not to see it again (settings::kRendererWarning).
void ShowDeviceNotice(DeviceState& state) {
  rhi::DeviceNotice notice = state.renderer.device_notice();
  if (notice.empty()) {
    return;
  }
  std::string tried;
  for (const rhi::DeviceAttempt& attempt : state.renderer.device_report().attempts) {
    if (!attempt.why.empty()) {
      tried += std::string("\n  ") + rhi::DriverTitle(attempt.driver) + ": " + attempt.why;
    }
  }
  if (!tried.empty()) {
    notice.text += "\n\nTried first:" + tried;
  }
  platform::LogWarn("render: {}: {}", notice.title, notice.text);
  if (state.options.hidden || !settings::settingsBool(settings::kRendererWarning)) {
    return;
  }
  if (platform::ShowMessage(platform::MessageKind::kWarning, notice.title, notice.text, {"OK", "Don't Show Again"}, &state.window) == 1) {
    settings::settingsSet(settings::kRendererWarning, "false");
    settings::settingsSave();
  }
}

}  // namespace

// The device and its window.

void renderDeviceConfigure(const RenderDeviceOptions& options) {
  DeviceState& state = State();
  state.options = options;
  state.configured = std::chrono::steady_clock::now();
  state.nextResize = 0;
  state.nextDrag = 0;
}

bool renderDeviceParseSize(std::string_view text, uint32_t* width, uint32_t* height) {
  return ParseSizeFront(text, width, height) && text.empty();
}

bool renderDeviceParseResizes(std::string_view text, std::vector<RenderDeviceResize>* resizes) {
  resizes->clear();
  while (!text.empty()) {
    RenderDeviceResize resize;
    const std::from_chars_result second = std::from_chars(text.data(), text.data() + text.size(), resize.second);
    if (second.ec != std::errc{} || second.ptr == text.data() + text.size() || *second.ptr != ':') {
      return false;
    }
    text.remove_prefix(static_cast<size_t>(second.ptr - text.data()) + 1);
    if (!ParseSizeFront(text, &resize.width, &resize.height) || (!text.empty() && text.front() != ',')) {
      return false;
    }
    if (!text.empty()) {
      text.remove_prefix(1);
    }
    resizes->push_back(resize);
  }
  std::stable_sort(resizes->begin(), resizes->end(), [](const RenderDeviceResize& a, const RenderDeviceResize& b) { return a.second < b.second; });
  return !resizes->empty();
}

gpu::D3DDevice* renderDeviceCreate(uint32_t width, uint32_t height) {
  DeviceState& state = State();
  if (state.started.load()) {
    return &state.device;
  }
  SetLogSink(RenderLogToPlatform);
  if (state.options.windowWidth != 0 && state.options.windowHeight != 0) {
    width = state.options.windowWidth;  // the program's --window over the present parameters' size
    height = state.options.windowHeight;
  }
  platform::WindowDesc desc;
  desc.title = kWindowTitle;
  desc.width = width;
  desc.height = height;
  desc.hidden = state.options.hidden;
  desc.opengl = rhi::WindowNeedsOpenGL(state.options.driver);
  if (!state.window.Create(desc)) {
    platform::LogError("render: the window could not be made, so there is no render device");
    return nullptr;
  }
  state.windowThread = std::this_thread::get_id();
  state.surface = std::make_unique<WindowSurface>(state.window);
  Renderer::Options options;
  options.validation = state.options.validation;
  options.driver = state.options.driver;
  options.vsync = state.options.vsync;
  options.install = InstallFolder();
  options.made_textures = MadeTextures();
  // The pipelines this PC's earlier runs made, beside its settings, so the pipeline workers make them again as the device
  // starts instead of a frame waiting on each the first time it is drawn (rhi.h, Device::LoadPipelineList).
  if (const std::filesystem::path folder = settings::settingsFolder(); !folder.empty()) {
    options.pipeline_list = folder / "pipelines.bin";
  }
  const std::filesystem::path shipped = platform::ShippedFolder();
  options.shader_folder = shipped / "shaders";
  options.materials = shipped / "data" / "model_materials.bin";
  options.pipeline_list_shipped = shipped / "data" / "pipelines.bin";
  options.thread_start = [] { platform::SetCurrentThreadName("render"); };
  options.ray_queries = gRayQueriesAsked.load(std::memory_order_relaxed);
  if (!state.renderer.Start(*state.surface, options)) {
    if (state.renderer.no_graphics_device()) {
      // No graphics card or driver the renderer can draw with: the player is told which were tried and why each
      // failed (no box over a hidden test window; the log has it); the game cannot run (exit code 1, as for a platform
      // that could not start).
      if (!state.options.hidden) {
        platform::ShowMessage(platform::MessageKind::kError, "DeTiP: no compatible graphics card", state.renderer.device_report().failure, {"OK"}, &state.window);
      }
      platform::LogError("render: no compatible graphics card or driver, so the program ends: {}", state.renderer.device_report().failure);
      QuickExit(1);
    }
    platform::LogError("render: the renderer could not start on the window (install {}), so there is no render device", options.install.string());
    state.surface.reset();
    state.window.Destroy();
    return nullptr;
  }
  if (state.options.fullscreen && !state.options.hidden) {
    state.window.SetFullscreen(true);
  }
  ShowDeviceNotice(state);
  FollowWindow(state, state.window.PixelWidth(), state.window.PixelHeight());
  state.started.store(true);
  state.window.SetLiveResizeCallback(FollowLiveResize, &state);
  renderHudInit(state.window, state.options.hud);
  renderMovieScreenInstall();
  AtQuickExit(renderDeviceShutdown);
  platform::LogInfo("render: device made, a {} by {} window ({} by {} pixels), {} installed textures{}", width, height, state.window.PixelWidth(), state.window.PixelHeight(), state.renderer.textures().count(), options.validation ? ", validation on" : "");
  return &state.device;
}

void renderDeviceShutdown() {
  DeviceState& state = State();
  if (!state.started.exchange(false)) {
    return;
  }
  state.frame = nullptr;  // a frame left open is dropped with the renderer's frames
  state.window.SetLiveResizeCallback(nullptr, nullptr);
  renderMovieScreenRemove();
  renderHudShutdown();
  state.renderer.Stop();
  renderScreenshotsFinish();  // the pictures the renderer read back before it stopped, written
  state.surface.reset();
  state.window.Destroy();
}

void renderDeviceSetWindowSize(uint32_t width, uint32_t height) {
  DeviceState& state = State();
  state.options.windowWidth = width;
  state.options.windowHeight = height;
  if (state.started.load()) {
    platform::LogInfo("render: the window is resized to {} by {} (the PC settings)", width, height);
    state.window.SetSize(width, height);
  }
}

void renderDeviceSetRenderSize(const RenderSizeSetting& size) {
  DeviceState& state = State();
  if (!state.started.load()) {
    state.size = size;
    return;
  }
  std::lock_guard lock(state.pendingSizeMutex);
  state.pendingSize = size;
}

void renderDeviceSetFullscreen(bool fullscreen) {
  DeviceState& state = State();
  state.options.fullscreen = fullscreen;
  if (state.started.load() && !state.options.hidden && state.window.IsFullscreen() != fullscreen) {
    platform::LogInfo("render: the window goes {} (the PC settings)", fullscreen ? "fullscreen" : "back to a window");
    state.window.SetFullscreen(fullscreen);
  }
}

void renderDeviceSetVsync(bool vsync) {
  DeviceState& state = State();
  state.options.vsync = vsync;
  if (state.started.load()) {
    state.renderer.SetVsync(vsync);
  }
}

void renderDeviceSetFrameLimit(uint32_t framesPerSecond) {
  State().options.frameLimit = framesPerSecond;
}

namespace {

// The graphics options (render_device.h), read by the render jobs on other threads.
std::atomic<bool> gFurPhysics{true};
std::atomic<bool> gMembraneMotion{true};
std::atomic<bool> gScreenEffects{true};

}  // namespace

void renderDeviceSetFurPhysics(bool on) {
  gFurPhysics.store(on, std::memory_order_relaxed);
}

void renderDeviceSetMembraneMotion(bool on) {
  gMembraneMotion.store(on, std::memory_order_relaxed);
}

void renderDeviceSetScreenEffects(bool on) {
  gScreenEffects.store(on, std::memory_order_relaxed);
}

bool renderDeviceFurPhysics() {
  return gFurPhysics.load(std::memory_order_relaxed);
}

bool renderDeviceMembraneMotion() {
  return gMembraneMotion.load(std::memory_order_relaxed);
}

bool renderDeviceScreenEffects() {
  return gScreenEffects.load(std::memory_order_relaxed);
}

bool renderDeviceHasCompute() {
  DeviceState& state = State();
  return state.started.load() && state.renderer.has_compute();
}

void renderDeviceSetDeferred(bool on) {
  State().renderer.SetDeferred(on);
}

void renderDeviceSetDeferredFlip(uint32_t frames) {
  State().renderer.SetDeferredFlip(frames);
}

bool renderDeviceDeferredAvailable() {
  DeviceState& state = State();
  return state.started.load() && state.renderer.deferred_available();
}

void renderDeviceSetRayTracing(bool on) {
  DeviceState& state = State();
  if (!state.started.load()) {
    gRayQueriesAsked.store(on, std::memory_order_relaxed);
  }
  state.renderer.SetRayTracing(on);
}

bool renderDeviceRayTracingAvailable() {
  DeviceState& state = State();
  return state.started.load() && state.renderer.ray_tracing_available();
}

bool renderDeviceRayQueriesAsked() {
  DeviceState& state = State();
  return state.started.load() && state.renderer.ray_queries_asked();
}

uint32_t renderDevicePixelWidth() {
  return State().width.load(std::memory_order_relaxed);
}

uint32_t renderDevicePixelHeight() {
  return State().height.load(std::memory_order_relaxed);
}

float renderDeviceDisplayAspect() {
  return State().displayAspect.load(std::memory_order_relaxed);
}

float renderDevicePixelAspect() {
  return State().pixelAspect.load(std::memory_order_relaxed);
}

RenderPictureRect renderDevicePictureRect() {
  const DeviceState& state = State();
  return {state.pictureLeft.load(std::memory_order_relaxed), state.pictureTop.load(std::memory_order_relaxed), state.pictureWidth.load(std::memory_order_relaxed), state.pictureHeight.load(std::memory_order_relaxed)};
}

// The game's frames.

void renderDeviceBeginFrame(const float clearColour[3]) {
  DeviceState& state = State();
  if (!state.started.load()) {
    return;
  }
  // A draw whose pipeline a pipeline worker is still making is left out of its frame only in a played run with its
  // window shown; a replay and a hidden test run wait for it, so their pictures never depend on the workers' timing.
  // DETIP_PIPELINE_DEFERRAL=1 or 0 says which for a test.
  static const char* const forced = std::getenv("DETIP_PIPELINE_DEFERRAL");
  state.renderer.SetPipelineDeferral(forced ? forced[0] == '1' : !state.options.hidden && !replay::replayPlaying());
  if (state.frame != nullptr) {
    renderDeviceEndFrame();
  }
  FrameSetup setup;
  setup.width = renderDevicePixelWidth();
  setup.height = renderDevicePixelHeight();
  state.previousWidth = state.frameWidth;
  state.previousHeight = state.frameHeight;
  state.frameWidth = setup.width;
  state.frameHeight = setup.height;
  setup.display_aspect = renderDeviceDisplayAspect();
  setup.shown_aspect = state.shownAspect.load(std::memory_order_relaxed);
  setup.tick = state.frames;
  setup.clear_colour[0] = clearColour[0];
  setup.clear_colour[1] = clearColour[1];
  setup.clear_colour[2] = clearColour[2];
  setup.clear_colour[3] = 1.0f;
  state.frame = &state.renderer.BeginFrame(setup);
  for (DeviceState::Early& early : state.early) {
    if (early.offscreen) {
      renderDeviceAddOffscreenToFrame(*early.offscreen, early.view, early.works);
    } else {
      renderDeviceAddToFrame(early.pass, early.view, early.works);
    }
  }
  state.early.clear();
}

void renderDeviceEndFrame() {
  DeviceState& state = State();
  if (!state.started.load()) {
    return;
  }
  if (state.frame == nullptr) {
    constexpr float kBlack[3] = {0.0f, 0.0f, 0.0f};
    renderDeviceBeginFrame(kBlack);  // a swap with no frame begun (the loading screen draws only its UI)
  }
  renderScreenshotsTick(state.renderer);
  debug::debugPointersTick();  // native only: the --pointer-debug scan, when one is due
  state.frame->SetOverlay(renderHudCapture());
  state.renderer.EndFrame(*state.frame);
  state.frame = nullptr;
  ++state.frames;
  if (const uint32_t rate = FrameRate(state); rate != 0) {
    DETIP_ZONE("pace frame");
    const profile::FrameStatScope stat(profile::FrameStat::kPace);
    state.pace.Wait(rate, !state.options.hidden);
  }
  // Only the window's own thread takes its events: the boot movies are presented from the movie thread.
  const bool taken = state.eventsTaken.exchange(false);
  if (!taken && std::this_thread::get_id() == state.windowThread) {
    PumpWindow(state, Pump::kInside);
  }
}

void renderDeviceDropFrame() {
  DeviceState& state = State();
  if (state.started.load() && state.frame != nullptr) {
    state.renderer.DropFrame(*state.frame);
    state.frame = nullptr;
  }
}

void renderDeviceHoldFrame() {
  DeviceState& state = State();
  if (state.started.load() && state.frame != nullptr) {
    state.frame->Hold();
  }
}

bool renderDevicePumpEvents(RenderDeviceFrame frame, void* user) {
  DETIP_ZONE("renderDevicePumpEvents");
  const profile::FrameStatScope stat(profile::FrameStat::kPump);
  DeviceState& state = State();
  state.liveFrame = frame;
  state.liveFrameUser = user;
  PumpWindow(state, frame != nullptr ? Pump::kFrame : Pump::kBoot);
  state.liveFrame = nullptr;
  state.liveFrameUser = nullptr;
  if (state.liveFrames != 0) {
    platform::LogInfo("render: the live resize ended; {} frames of the game ran inside it", state.liveFrames);
    state.liveFrames = 0;
  }
  state.eventsTaken.store(true);
  return !platform::QuitRequested();
}

// The installed textures.

TextureId renderFindInstalledTexture(Aid aid, std::string_view name) {
  DeviceState& state = State();
  if (!state.started.load()) {
    return {};
  }
  const TextureId byAid = aid != 0 ? state.renderer.FindTexture(aid) : TextureId{};
  return byAid ? byAid : state.renderer.textures().FindByName(name);
}

void renderLoadInstalledTexture(TextureId texture) {
  DeviceState& state = State();
  if (state.started.load() && texture) {
    state.renderer.LoadTexture(texture);
  }
}

void renderReleaseInstalledTexture(TextureId texture) {
  DeviceState& state = State();
  if (state.started.load() && texture) {
    state.renderer.ReleaseTexture(texture);
  }
}

bool renderInstalledTextureSize(TextureId texture, uint32_t* width, uint32_t* height) {
  DeviceState& state = State();
  const TextureInfo* const info = state.started.load() && texture ? state.renderer.textures().Info(texture) : nullptr;
  if (info == nullptr) {
    return false;
  }
  *width = info->width;
  *height = info->height;
  return true;
}

bool renderReadInstalledTexels(TextureId texture, uint32_t row, uint32_t count, uint32_t* texels) {
  const InstalledTextures& textures = State().renderer.textures();
  const TextureInfo* const info = texture ? textures.Info(texture) : nullptr;
  if (info == nullptr) {
    return false;
  }
  std::string error;
  const std::optional<DdsImage> image = DdsImage::Read(textures.content() / info->file, &error);
  if (!image || image->format() != rhi::Format::kBGRA8 || row >= image->height() || count > image->width()) {
    platform::LogWarn("render: {} cannot be read as a table ({})", info->name, error);
    return false;
  }
  std::memcpy(texels, image->Level(0, 0, 0).data() + size_t{image->RowBytes(0)} * row, size_t{count} * sizeof(uint32_t));
  return true;
}

Renderer* renderDeviceRenderer() {
  DeviceState& state = State();
  return state.started.load() ? &state.renderer : nullptr;
}

void renderDeviceAddToFrame(PassId pass, const View& view, const std::vector<std::shared_ptr<const Work>>& works) {
  DeviceState& state = State();
  if (!state.started.load()) {
    return;
  }
  if (state.frame == nullptr) {
    state.early.push_back({pass, std::nullopt, view, works});
    return;
  }
  Pass& slot = state.renderer.BeginPass(*state.frame, pass, FitToFrame(state, view));
  for (const std::shared_ptr<const Work>& work : works) {
    slot.Add(work);
  }
}

void renderDeviceJoinFrame(PassId pass, const std::vector<std::shared_ptr<const Work>>& works) {
  DeviceState& state = State();
  if (!state.started.load() || state.frame == nullptr) {
    return;
  }
  Pass& slot = state.renderer.JoinPass(*state.frame, pass);
  for (const std::shared_ptr<const Work>& work : works) {
    slot.Add(work);
  }
}

void renderDeviceAddOffscreenToFrame(const Offscreen& target, const View& view, const std::vector<std::shared_ptr<const Work>>& works) {
  DeviceState& state = State();
  if (!state.started.load()) {
    return;
  }
  if (state.frame == nullptr) {
    state.early.push_back({PassId::kCount, target, view, works});
    return;
  }
  Pass& pass = state.renderer.BeginOffscreen(*state.frame, target, view);
  for (const std::shared_ptr<const Work>& work : works) {
    pass.Add(work);
  }
}

TextureId renderDeviceCreateRenderTexture(const RenderTextureDesc& desc) {
  DeviceState& state = State();
  return state.started.load() ? state.renderer.CreateRenderTexture(desc) : TextureId{};
}

void renderDeviceReleaseRenderTexture(TextureId texture) {
  DeviceState& state = State();
  if (state.started.load() && texture) {
    state.renderer.ReleaseRenderTexture(texture);
  }
}

bool renderDeviceDescribeRenderTexture(TextureId texture, RenderTextureDesc* desc) {
  DeviceState& state = State();
  return state.started.load() && state.renderer.DescribeRenderTexture(texture, desc);
}

TextureId CreateGameTexture(uint32_t width, uint32_t height, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t levels, [[maybe_unused]] uint32_t usage, [[maybe_unused]] uint32_t format, [[maybe_unused]] uint32_t pool, [[maybe_unused]] uint32_t type) {
  return renderDeviceCreateRenderTexture({width, height, false});
}

void Release(TextureId texture) {
  if (IsRenderTexture(texture)) {
    renderDeviceReleaseRenderTexture(texture);
  }
}

void Release(BufferId buffer) {
  if (Renderer* const renderer = renderDeviceRenderer(); renderer != nullptr && buffer) {
    renderer->buffers().Release(buffer);
  }
}

void renderDeviceSetUserClipPlane(gpu::D3DDevice* device, uint32_t index, const ml::mlVec4* plane) {
  if (device != nullptr && index < gpu::kUserClipPlanes) {
    device->userClipPlanes[index] = *plane;
  }
}

void renderDeviceSetUserClipPlanesEnabled(gpu::D3DDevice* device, uint32_t mask) {
  if (device != nullptr) {
    device->userClipPlanesEnabled = mask & ((1u << gpu::kUserClipPlanes) - 1);
  }
}

// The game's device calls.

gpu::D3DDevice* renderGetDevice() {
  DeviceState& state = State();
  return state.started.load() ? &state.device : nullptr;
}

// The GPU waits (render_device.h): nothing to wait for natively.
void renderDeviceBlockUntilIdle([[maybe_unused]] gpu::D3DDevice* device) {}
DETIP_NATIVE(sub_82669038, renderDeviceBlockUntilIdle);

void renderDeviceBlockOnFence([[maybe_unused]] gpu::D3DDevice* device, [[maybe_unused]] uint32_t fence) {}
DETIP_NATIVE(sub_82668C98, renderDeviceBlockOnFence);

void WaitIdle() {
  renderDeviceBlockUntilIdle(renderGetDevice());
}

gpu::D3DDevice* renderGetDeviceSlot() {
  return nullptr;
}

int32_t renderGetBackBufferWidth() {
  return static_cast<int32_t>(renderDevicePixelWidth());
}

int32_t renderGetBackBufferHeight() {
  return static_cast<int32_t>(renderDevicePixelHeight());
}

void renderDeviceSetGammaRamp([[maybe_unused]] gpu::D3DDevice* device, [[maybe_unused]] uint32_t flags, const uint16_t* ramp) {
  frame::GammaRamp table;
  std::memcpy(table.data(), ramp, sizeof(table));
  State().renderer.SetGammaRamp(table);
}

void renderDeviceSetViewport(gpu::D3DDevice* device, const renderViewport_s* viewport) {
  if (device != nullptr) {  // none when the renderer could not start; the game goes on without drawing
    device->viewport = *viewport;
  }
}

void drawVertexShaderDx9Init() {}

void drawVertexDeclarationDx9Init() {}

void drawPixelShaderDx9Init() {}

void drawOffscreenInit() {}
DETIP_NATIVE(sub_82204560, drawOffscreenInit);

// The loading screen's device calls.

void SetPostColourRenderTarget() {}

// The loading screen clears its target and then draws its UI alone, so a frame of its own begins here.
void ClearTarget([[maybe_unused]] uint32_t flags, const float* colour, [[maybe_unused]] float depth, [[maybe_unused]] uint32_t stencil) {
  renderDeviceDropFrame();
  renderDeviceBeginFrame(colour);
}

// The camera's full screen viewport (its D3DVIEWPORT9 bytes, camMainInit's) set on the device.
void SetFullScreenViewport() {
  gpu::D3DDevice* device = renderGetDevice();
  if (device == nullptr) {
    return;
  }
  static_assert(sizeof(renderViewport_s) == sizeof(cam::camMainWorkspace_s::FullScreenViewport));
  renderViewport_s viewport;
  std::memcpy(&viewport, cam::camMainGetWorkspace()->FullScreenViewport, sizeof(viewport));
  renderDeviceSetViewport(device, &viewport);
}

void SetUsingFloatingPointDepthBuffer(uint32_t on) {
  video::videoMainGetWorkspace()->reversedDepth = static_cast<int32_t>(on);
}

void ResetDepthStateForUi() {}

void ResolveToFrontBuffer([[maybe_unused]] float clearDepth) {}

void SynchronizeToPresentationInterval() {}

void SwapFrontBuffer() {
  renderDeviceEndFrame();
}

}  // namespace detip::native::render

namespace detip::native::gpu {

uint32_t* D3DDeviceGetOwnerThread(D3DDevice* device) {
  return &device->ownerThread;
}

}  // namespace detip::native::gpu

#pragma once

// The renderer: the frame core on a surface, the frame's named targets, the installed textures, the overlay, and the
// render thread that records the frames the game hands it (docs/native_renderer.md 3.4 and 3.13).
//
// Threads. The game thread starts and stops it and builds frames (BeginFrame, BeginPass, EndFrame). The render thread,
// started by Start, owns everything on the GPU: it waits for a queued frame, walks the frame script, draws the overlay
// and presents (or, asked by PresentAgain while no frames come, shows the last frame again). The queue keeps one frame
// of space: the game builds frame N + 1 while frame N records, and BeginFrame waits while both frames are taken. The
// GPU keeps two frames in flight on top (frame/frame_core.h).

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "render/deferred/deferred_debug_view.h"
#include "render/deferred/deferred_light_memory.h"
#include "render/deferred/deferred_lighting.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_core.h"
#include "render/frame/frame_depth_resolve.h"
#include "render/frame/frame_fade_smooth.h"
#include "render/frame/frame_rect_clear.h"
#include "render/frame/frame_script.h"
#include "render/frame/frame_targets.h"
#include "render/frame/frame_textures.h"
#include "render/models/model_buffers.h"
#include "render/models/model_materials.h"
#include "render/overlay/overlay.h"
#include "render/post/post_smaa.h"
#include "render/raytracing/ray_bounce.h"
#include "render/raytracing/ray_direct.h"
#include "render/raytracing/ray_emitters.h"
#include "render/raytracing/ray_lighting.h"
#include "render/raytracing/ray_reflections.h"
#include "render/raytracing/ray_scene.h"
#include "render/render_frame.h"
#include "render/render_surface.h"
#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/installed_textures.h"
#include "render/textures/pattern_textures.h"
#include "render/textures/render_textures.h"
#include "render/textures/stream_textures.h"

namespace detip::native::render {

class Renderer {
 public:
  struct Options {
    rhi::Driver driver = rhi::Driver::kAuto;  // the graphics API the backend runs on, where it has a choice
    bool validation = false;
    bool vsync = true;
    std::filesystem::path shader_folder = frame::DefaultShaderFolder();
    // The pipelines made in earlier runs, made again by the pipeline workers as the device starts and added to as it
    // stops, and the list the program ships with, only read (rhi.h, Device::LoadPipelineList); empty for none.
    std::filesystem::path pipeline_list;
    std::filesystem::path pipeline_list_shipped;
    std::filesystem::path install;  // the folder holding content/
    std::vector<TextureInfo> made_textures;  // textures beside the install's (textures/installed_textures.h)
    std::filesystem::path materials = DefaultMaterials();  // the model material table (models/model_materials.h)
    std::function<void()> thread_start;  // run first on the render thread: its owner names it there
    // Ray queries asked of the device (rhi::DeviceOptions::ray_queries): only while ray tracing is on, as the program
    // starts (docs/native_sdl_raytracing.md 7.2).
    bool ray_queries = false;
  };

  struct Stats {
    uint64_t frames = 0;          // frames presented
    uint64_t recorded = 0;        // records recorded, all frames
    uint64_t dropped = 0;         // records that could not record
  };

  // The model material table the build puts beside the programs: data/model_materials.bin.
  static std::filesystem::path DefaultMaterials();

  Renderer();
  ~Renderer();
  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;

  // Game thread: the install's tables read, the device on the surface, the render thread started. False (logged) when
  // any of them fails. The surface must outlive Stop.
  bool Start(const Surface& surface, const Options& options);
  // Game thread: the queued frames finished, the render thread and everything on the GPU stopped.
  void Stop();

  // After Start failed: whether it was for want of a graphics device (no GPU or driver any backend could use; the
  // backend has told the player), rather than for the install.
  bool no_graphics_device() const { return no_graphics_device_; }
  // After Start: the drivers tried and, when no device could be made, the message for the player (rhi.h).
  const rhi::DeviceReport& device_report() const { return core_.device_report(); }
  // After Start: what the player is told about the device chosen (the compatibility renderer's warning), or nothing.
  rhi::DeviceNotice device_notice() const { return core_.device() ? core_.device()->notice() : rhi::DeviceNotice{}; }
  // After Start: whether the device runs compute work (the fur physics prepass); false before and on OpenGL 3.3.
  bool has_compute() const { return core_.device() != nullptr && core_.device()->features().compute; }

  // Game thread: a frame to build, waiting while both frames are taken.
  Frame& BeginFrame(const FrameSetup& setup);
  // The job that builds a pass: the pass with its view. Its producer slot when more than one job adds to it.
  Pass& BeginPass(Frame& frame, PassId pass, const View& view, uint32_t producer = 0);
  // A producer whose records do not read the pass's view (screen space draws in pixels of their own): the pass as it
  // is, its view left as the producers that read it set it.
  Pass& JoinPass(Frame& frame, PassId pass, uint32_t producer = 0);
  // The job that builds it: a pass drawn into a render texture ahead of the frame's script (render_frame.h, Offscreen),
  // recorded in the order such passes are begun.
  Pass& BeginOffscreen(Frame& frame, const Offscreen& target, const View& view);
  // Game thread: the frame to the render thread.
  void EndFrame(Frame& frame);
  // Game thread, instead of EndFrame: a begun frame given up, its records dropped and nothing presented. Its offscreen
  // passes are kept for the next frame begun, as what they draw outlives the frame.
  void DropFrame(Frame& frame);

  // Any thread after Start: the installed textures by aid or name.
  TextureId FindTexture(Aid aid) const { return textures_.Find(aid); }
  const InstalledTextures& textures() const { return textures_; }

  // Any thread after Start: the model material table, and the buffers of geometry made once (a model's meshes), made
  // and released from any thread and uploaded with the next frame (models/model_buffers.h).
  const models::MaterialTable& materials() const { return materials_; }
  models::ModelBuffers& buffers() { return buffers_; }

  // Any thread after Start: an installed texture uploaded with the next frame the render thread records, ahead of its
  // first bind (decision 7.13: when its asset loads, so a draw never waits on a DDS read), and let go again when its
  // asset closes (bound again later, it loads again). Requests run in the order they were made; ids that are not
  // installed textures are ignored. A load's file starts being read at once, on a reader thread (InstalledTextures'
  // Prefetch), so the upload rarely waits on the disk.
  void LoadTexture(TextureId texture);
  void ReleaseTexture(TextureId texture);

  // Any thread after Start: a texture the CPU writes while it is shown (a movie's plane of width by height samples, a page
  // of the font cache's glyphs), its texels or a rectangle of them (uploaded ahead of the next frame recorded), and its
  // release (textures/stream_textures.h).
  TextureId CreateStreamTexture(uint32_t width, uint32_t height) { return streams_.Create(width, height); }
  void UpdateStreamTexture(TextureId texture, std::vector<uint8_t> texels) { streams_.Update(texture, std::move(texels)); }
  void UpdateStreamTextureRegion(TextureId texture, uint32_t x, uint32_t y, uint32_t width, uint32_t height, std::vector<uint8_t> texels) { streams_.UpdateRegion(texture, x, y, width, height, std::move(texels)); }
  void ReleaseStreamTexture(TextureId texture) { streams_.Release(texture); }

  // Any thread after Start: a texture the GPU draws into for the game (offscreen passes), made with the next frame, and
  // its release (textures/render_textures.h).
  TextureId CreateRenderTexture(const RenderTextureDesc& desc) { return renders_.Create(desc); }
  void ReleaseRenderTexture(TextureId texture) { renders_.Release(texture); }
  // Any thread after Start: a 2D render texture given its texels by the CPU instead (render_textures.h, Write).
  void WriteRenderTexture(TextureId texture, std::vector<uint8_t> texels) { renders_.Write(texture, std::move(texels)); }
  bool DescribeRenderTexture(TextureId texture, RenderTextureDesc* desc) { return renders_.Describe(texture, desc); }

  // Any thread after Start: a picture of a mod's pattern, read on a worker thread and uploaded with the next frame after,
  // and its release (textures/pattern_textures.h).
  TextureId CreatePatternTexture(std::string name, PatternTextures::Reader read) { return patterns_.Create(std::move(name), std::move(read)); }
  // Its picture asked of its reader again, and drawn as it was until then.
  void RefreshPatternTexture(TextureId texture) { patterns_.Refresh(texture); }
  void ReleasePatternTexture(TextureId texture) { patterns_.Release(texture); }

  // Any thread: the last frame shown again, for a window resized while no frames come (the system's live resize loop,
  // platform_window.h). The swapchain follows the surface's size, the last front image is fitted onto it at the shape it
  // was shown at (black around it), or at `shown_aspect` when given (a stretched picture filling the window's new shape),
  // with its overlay over it, and the frame's targets are made `width`
  // by `height` for the frames to come. Asks made before the render thread gets to one are merged into the last, and a
  // frame handed over in the meantime takes their place, as it presents at the surface's size itself.
  void PresentAgain(uint32_t width, uint32_t height, float shown_aspect = 0.0f);

  // Any thread: the front image (kFront, the game's frame without the overlay) of the next frame handed over (EndFrame),
  // read back to the CPU once it is presented and handed to `done` on the render thread. For screenshots and checks. The
  // ask goes with that frame, so asks made for frames in a row are each answered with their own frame however far the
  // render thread is behind; a second ask before a frame is handed over replaces the first.
  void ReadFront(std::function<void(std::optional<rhi::ReadImage>)> done);
  // Any thread: the scene of the next frame handed over, as the UI pass begins (kPost: the game's frame without its UI or
  // the overlay), read back once the frame is presented and handed to `done` on the render thread. For the camera tool's
  // photos (game/render/render_photo.h), as the console resolved the frame before the UI drew. Asks behave as ReadFront's.
  void ReadScene(std::function<void(std::optional<rhi::ReadImage>)> done);
  // Any thread: a render texture as the next frame handed over leaves it, read back once that frame is presented and handed
  // to `done` on the render thread. `whole` is false when a draw of that frame was left out, its pipeline still being made
  // (SetPipelineDeferral). Unlike the two above, several asks for one frame are all answered.
  using ReadTextureDone = std::function<void(std::optional<rhi::ReadImage> image, bool whole)>;
  void ReadRenderTexture(TextureId texture, ReadTextureDone done);

  // Any thread: the opaque pass drawn the deferred way (docs/native_deferred.md), from the next frame recorded. Only on a
  // device that can (deferred_available); on others, and until a device is made, every frame is drawn forward. A frame
  // is all forward or all deferred: the path is read once as each frame starts recording, and nothing the game builds
  // depends on it.
  void SetDeferred(bool on) { deferred_wanted_.store(on, std::memory_order_relaxed); }
  // Any thread: a test of the switch, the path flipped every `frames` frames (0 leaves it to SetDeferred).
  void SetDeferredFlip(uint32_t frames) { deferred_flip_.store(frames, std::memory_order_relaxed); }
  // After Start: whether the device can draw the deferred way (not the OpenGL tiers, and the G-buffer's formats).
  bool deferred_available() const;

  // Any thread: ray tracing (docs/native_sdl_raytracing.md): the scene's acceleration structures built for each frame
  // drawn the deferred way (raytracing/ray_scene.h), from the next frame recorded. Only on a device made with ray queries
  // that has them (ray_tracing_available); the structures are let go again when it is turned off.
  void SetRayTracing(bool on) { ray_tracing_wanted_.store(on, std::memory_order_relaxed); }
  // After Start: whether the device was asked for ray queries and has them.
  bool ray_tracing_available() const { return core_.device() != nullptr && core_.device()->features().ray_queries; }
  // After Start: whether the device was asked for them (Options::ray_queries), had it them or not.
  bool ray_queries_asked() const { return ray_queries_asked_; }

  // Any thread: whether a draw whose pipeline is not made yet is left out of its frame while a pipeline worker makes it
  // (on) or waits for it (off: replays and tests, whose pictures must not depend on the workers' timing). Before Start,
  // and on a backend that makes pipelines only on its own thread, every draw waits (rhi.h, RequestPipeline).
  void SetPipelineDeferral(bool on);
  // Any thread.
  void SetVsync(bool vsync);
  void SetGammaRamp(const frame::GammaRamp& ramp);
  Stats stats() const;

 private:
  // A ReadRenderTexture ask.
  struct TextureRead {
    TextureId texture;
    ReadTextureDone done;
  };

  // An upload or a release asked for by LoadTexture and ReleaseTexture, run by the render thread.
  struct TextureRequest {
    TextureId texture;
    bool load = true;
  };

  // A size PresentAgain makes the frame's targets at.
  struct FrameSize {
    uint32_t width = 0;
    uint32_t height = 0;
    float shown_aspect = 0.0f;  // the shape the last frame is shown at; the shape it was shown at when 0
  };

  // What the last frame presented showed, held for PresentAgain: its front image (kept alive past a resize of the
  // targets), its size and aspect, and its overlay. Render thread only.
  struct Shown {
    rhi::TexturePtr front;
    uint32_t width = 0;
    uint32_t height = 0;
    float aspect = 0.0f;
    std::shared_ptr<const overlay::OverlayFrame> overlay;
  };

  // The render thread: it takes the device, records the frames handed to it until Stop, and lets the device go.
  void RenderThread();
  void RecordFrames();
  void RunTextureRequests(rhi::CommandList* commands);
  void RecordFrame(Frame& frame);
  // Every record's compute work (Work::RecordCompute), before the frame's passes.
  void RecordCompute(rhi::CommandList* commands, const FrameSetup& setup, const Frame& frame);
  frame::FrameContext Context(rhi::CommandList* commands, const FrameSetup& setup);
  // The Deferred Pass option's forward draw groups its view shows, each drawn again alone (deferred_debug_view.h).
  void RecordDrawGroups(rhi::CommandList* commands, const FrameSetup& setup, const Frame& frame);
  // The checker of the frame's faded models (Work::Faded) smoothed in the post surface, once the depth of field and the fog
  // are drawn over it (frame/frame_fade_smooth.h).
  void SmoothFaded(rhi::CommandList* commands, const FrameSetup& setup, const Frame& frame);
  void RecordOffscreen(rhi::CommandList* commands, const FrameSetup& setup, const Offscreen& target, const Pass& pass, uint64_t& recorded, uint64_t& dropped);
  void RecordStep(rhi::CommandList* commands, const FrameSetup& setup, const frame::ScriptStep& step, const std::array<Pass, Frame::kProducers>& producers, uint64_t& recorded, uint64_t& dropped);
  void RecordPresentAgain(const FrameSize& size);
  void PresentWithOverlay(const frame::FrontImage& front, const overlay::OverlayFrame* overlay);
  void RunCopy(rhi::CommandList* commands, const frame::ScriptCopy& copy);
  // Whether a step of the script that only clears need not: a shadow map or the reflection, which its own pass alone draws
  // into, still holds the last clear. Notes what the step leaves there (cleared_).
  bool StillClear(PassId pass, bool has_work);
  // Whether the first record of the frame's pass draws the whole of its target (Work::DrawsWhole).
  bool Redraws(PassId pass) const;
  // Whether anything of the frame being recorded reads the scene's colour as copied before the transparent pass: a record
  // (Work::ReadsSceneCopy), the deferred renderer's glow of what it drew forward, or the Deferred Pass option's views.
  bool ReadsSceneCopy() const;
  // The scene copied for a ReadScene ask, as the UI pass begins (scene_copy_).
  void CopySceneForRead(rhi::CommandList* commands);
  // Render thread: whether this frame draws the deferred way, its G-buffer made or let go to match.
  bool ChooseDeferred();
  // The opaque step the deferred way (docs/native_deferred.md 2.1): the G-buffer fill, the lighting into kMain, then
  // what has no G-buffer form drawn forward over it.
  void RecordOpaqueDeferred(rhi::CommandList* commands, const FrameSetup& setup, const frame::ScriptStep& step, const std::array<Pass, Frame::kProducers>& producers, uint64_t& recorded, uint64_t& dropped);
  // Render thread, at the start of the opaque step of a frame drawn the deferred way: the scene's acceleration structures
  // built from the step's records while ray tracing is on (raytracing/ray_scene.h), let go while it is off. True when
  // the frame has a top level structure.
  bool BuildRays(rhi::CommandList* commands, const std::array<Pass, Frame::kProducers>& producers);
  // Render thread, after a frame drawn forward while the deferred path is asked for: some of its pipelines made, within
  // a budget of the frame's time, so the first deferred frame finds them made (ChooseDeferred waits for this).
  void WarmDeferred(rhi::CommandList* commands, const FrameSetup& setup);

  frame::FrameCore core_;
  frame::FrameTargets targets_;
  std::array<uint64_t, size_t(PassId::kCount)> cleared_{};  // by pass, FrameTargets::made when it left its targets only cleared; else 0
  frame::FrameTextures frame_textures_;
  frame::FrameRectClear rect_clear_;
  frame::FrameDepthResolve depth_resolve_;
  frame::FrameFadeSmooth fade_smooth_;
  post::PostSmaa smaa_;
  frame::FrameCache cache_;
  overlay::FrameOverlay overlay_;
  InstalledTextures textures_;
  StreamTextures streams_;
  RenderTextures renders_;
  PatternTextures patterns_;
  models::MaterialTable materials_;
  models::ModelBuffers buffers_;

  std::thread thread_;
  mutable std::mutex mutex_;
  std::condition_variable changed_;
  std::array<Frame, 2> frames_;
  std::array<bool, 2> taken_{};       // built, queued or recording
  std::deque<Frame*> queue_;
  std::deque<Frame::OffscreenPass> carried_offscreen_;  // a dropped frame's offscreen passes, for the next frame begun
  std::vector<TextureRequest> texture_requests_;
  bool stopping_ = false;
  std::optional<frame::GammaRamp> gamma_;
  std::function<void(std::optional<rhi::ReadImage>)> read_front_;  // ReadFront's ask, for the next frame handed over
  std::array<std::function<void(std::optional<rhi::ReadImage>)>, 2> frame_reads_;  // the asks frames_ carry
  std::function<void(std::optional<rhi::ReadImage>)> read_scene_;  // ReadScene's ask, for the next frame handed over
  std::array<std::function<void(std::optional<rhi::ReadImage>)>, 2> frame_scene_reads_;  // the asks frames_ carry
  std::function<void(std::optional<rhi::ReadImage>)> recording_scene_read_;  // render thread: the frame recording's ask
  std::vector<TextureRead> read_textures_;  // ReadRenderTexture's asks, for the next frame handed over
  std::array<std::vector<TextureRead>, 2> frame_texture_reads_;  // the asks frames_ carry
  rhi::TexturePtr scene_copy_;  // render thread: kPost as the UI pass began, for that ask
  std::optional<FrameSize> present_again_;  // PresentAgain's last ask, not yet shown
  Stats stats_;
  Shown shown_;
  bool no_graphics_device_ = false;
  std::atomic<bool> deferred_wanted_{false};
  std::atomic<uint32_t> deferred_flip_{0};
  std::atomic<bool> ray_tracing_wanted_{false};
  bool ray_queries_asked_ = false;
  // Render thread: the scene's acceleration structures, and whether this frame built a top level one.
  raytracing::RayScene rays_;
  raytracing::RayEmitters ray_emitters_;  // the glowing triangles the bounce and the ray traced lights light from
  raytracing::RayLighting ray_lighting_;
  raytracing::RayBounce ray_bounce_;
  raytracing::RayDirect ray_direct_;
  // The lights of glowing things off the view, by the opaque step that lights them (deferred/deferred_light_memory.h).
  std::map<uint32_t, deferred::LightMemory> light_memory_;
  const Frame* recording_frame_ = nullptr;  // the frame RecordFrame records (BuildRays reads its shadow passes' casters)
  raytracing::RayGather ray_gather_;
  std::atomic<bool> pipeline_deferral_{false};  // SetPipelineDeferral, handed to the device as each frame records
  // Render thread: the time frames waited on pipelines being made (docs/native_profiling.md), logged as the renderer
  // stops: in all, the frames that waited and the longest wait one had.
  void CountPipelineWaits();
  rhi::Device::PipelineWaits pipeline_waits_;
  uint32_t pipeline_wait_frames_ = 0;
  double pipeline_wait_worst_ms_ = 0.0;
  // Render thread: the path of the frame recording, the frames drawn forward since the last deferred one (the G-buffer
  // is let go after kDeferredRelease of them), and the frame's light table.
  bool deferred_frame_ = false;
  bool deferred_failed_ = false;
  bool deferred_logged_ = false;
  bool deferred_rooms_logged_ = false;
  bool point_lights_logged_ = false;
  uint32_t forward_frames_ = 0;
  deferred::LightTable lights_;
  // Render thread: the Deferred Pass option's views (deferred/deferred_debug_view.h).
  deferred::DebugView debug_view_;
  // Render thread: the deferred path's pipelines being made ahead by the pipeline workers (WarmDeferred), the device they
  // were made on, and how the making went: frames, and the most time a frame took asking for them.
  bool deferred_warming_ = false;
  const rhi::Device* deferred_warm_device_ = nullptr;
  uint32_t warm_frames_ = 0;
  double warm_most_ms_ = 0.0;
};

}  // namespace detip::native::render

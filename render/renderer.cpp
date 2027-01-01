#include "render/renderer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "render/frame/frame_context.h"
#include "render/models/model_work.h"
#include "render/race/race_work.h"
#include "render/terrain/terrain_work.h"
#include "render/frame/frame_script.h"
#include "render/frame/frame_targets.h"
#include "render/render_log.h"
#include "render/render_quality.h"

namespace detip::native::render {

namespace {

// A pass's name in the profiler (the render pass zones' text).
[[maybe_unused]] std::string_view PassLabel(PassId pass) {
  constexpr std::string_view kLabels[] = {"sun shadow 0", "sun shadow 1", "cube shadow", "screen mask", "reflection", "opaque", "scene effects 0", "sky", "particles before copy", "transparent", "particles after copy", "draw 2.5d", "dof fog", "scene effects 3", "exposure bloom", "scene effects 4", "ui"};
  static_assert(std::size(kLabels) == size_t(PassId::kCount), "a label per pass");
  return kLabels[size_t(pass)];
}

static_assert(size_t(frame::GpuMark::kPassLast) - size_t(frame::GpuMark::kPassFirst) + 1 == size_t(PassId::kCount), "a GPU mark per pass");
static_assert(size_t(frame::GpuMark::kCount) == profile::kFrameGpuColumns, "a frame statistics column per GPU mark");

// What a frame that took long to record spent its time on, for the log: the game waits for it a frame later.
class LongFrame {
 public:
  ~LongFrame() {
    if (Milliseconds(last_ - start_) >= kLongMs) {
      LogInfo("renderer: a frame took {:.0f} ms to record:{}", Milliseconds(last_ - start_), parts_);
    }
  }
  // What was done since the last call, or the start.
  void Did(std::string_view what) {
    const Clock::time_point now = Clock::now();
    if (const double ms = Milliseconds(now - last_); ms >= kLongMs * 0.1) {
      parts_ += std::format("{} {:.0f} ms {}", parts_.empty() ? "" : ",", ms, what);
    }
    last_ = now;
  }

 private:
  using Clock = std::chrono::steady_clock;
  static constexpr double kLongMs = 250.0;
  static double Milliseconds(Clock::duration time) { return std::chrono::duration<double, std::milli>(time).count(); }

  Clock::time_point start_ = Clock::now();
  Clock::time_point last_ = start_;
  std::string parts_;
};

// Whether the frames time their GPU work: while --frame-stats writes, and always in a profile build (its plots).
// The frames drawn forward after the last deferred one before the G-buffer is let go: a path flipped back and forth
// quickly keeps its targets.
constexpr uint32_t kDeferredRelease = 120;

// The G-buffer's targets (frame/frame_targets.cpp), in the fill's colour order.
constexpr Target kGBufferTargets[] = {Target::kGBufferBase, Target::kGBufferNormal, Target::kGBufferSpecular, Target::kGBufferRim, Target::kGBufferEmissive};

bool GpuTimingWanted() {
#if defined(DETIP_PROFILE)
  return true;
#else
  return profile::FrameStatsGpuOn();
#endif
}

// A pass's triangles into the frame statistics' own columns, for the passes that draw the scene's geometry.
void CountTriangles(PassId pass, uint64_t triangles) {
  using profile::FrameCount;
  switch (pass) {
    case PassId::kSunShadow0:
    case PassId::kSunShadow1:
    case PassId::kCubeShadow: profile::FrameStatsCount(FrameCount::kShadowTriangles, triangles); break;
    case PassId::kReflection: profile::FrameStatsCount(FrameCount::kReflectionTriangles, triangles); break;
    case PassId::kOpaque: profile::FrameStatsCount(FrameCount::kOpaqueTriangles, triangles); break;
    default: break;
  }
}

// A finished frame's GPU marks as times: the whole frame, then what ended at each mark after the start. Into the frame
// statistics' GPU columns, and plotted in microseconds in a profile build.
void ReportGpuTimes(const std::vector<double>& marks) {
  if (marks.size() < 2) {
    return;
  }
  std::array<double, profile::kFrameGpuColumns> times{};
  times[0] = marks.back();
  for (size_t i = 1; i < marks.size() && i < times.size(); ++i) {
    times[i] = std::max(marks[i] - marks[i - 1], 0.0);
  }
  if (profile::FrameStatsOn()) {
    profile::FrameStatsAddGpu(times.data(), times.size());
  }
#if defined(DETIP_PROFILE)
  static constexpr const char* kPlots[] = {"gpu frame us", "gpu uploads us", "gpu compute us", "gpu offscreen us", "gpu sun shadow 0 us", "gpu sun shadow 1 us", "gpu cube shadow us", "gpu screen mask us", "gpu reflection us", "gpu opaque us", "gpu scene effects 0 us", "gpu sky us", "gpu particles before copy us", "gpu transparent us", "gpu particles after copy us", "gpu draw 2.5d us", "gpu dof fog us", "gpu scene effects 3 us", "gpu exposure bloom us", "gpu scene effects 4 us", "gpu ui us", "gpu in frame us", "gpu present us"};
  static_assert(std::size(kPlots) == profile::kFrameGpuColumns, "a plot per GPU column");
  for (size_t i = 0; i < times.size(); ++i) {
    DETIP_PLOT(kPlots[i], times[i] * 1000.0);
  }
#endif
}

}  // namespace

void Frame::Clear() {
  offscreen_.clear();
  for (auto& producers : passes_) {
    for (Pass& pass : producers) {
      pass.works_.clear();
      pass.begun_ = false;
    }
  }
  overlay_ = nullptr;
  held_ = false;
}

std::filesystem::path Renderer::DefaultMaterials() {
  return frame::DefaultShaderFolder().parent_path() / "data" / "model_materials.bin";
}

Renderer::Renderer() = default;

Renderer::~Renderer() {
  Stop();
}

bool Renderer::Start(const Surface& surface, const Options& options) {
  if (thread_.joinable()) {
    return true;
  }
  if (!textures_.Open(options.install, options.made_textures)) {
    return false;
  }
  materials_.Open(options.materials);  // without it no model draws; the rest of the frame does
  frame::FrameCore::Options core_options;
  core_options.driver = options.driver;
  core_options.validation = options.validation;
  core_options.vsync = options.vsync;
  core_options.shader_folder = options.shader_folder;
  core_options.pipeline_list = options.pipeline_list;
  core_options.pipeline_list_shipped = options.pipeline_list_shipped;
  core_options.ray_queries = options.ray_queries;
  ray_queries_asked_ = options.ray_queries;
  if (!core_.Start(surface, core_options)) {
    no_graphics_device_ = core_.device() == nullptr;
    return false;
  }
  rhi::Device* device = core_.device();
  targets_.Init(device, &core_.bindings());
  textures_.Attach(device, &core_.bindings());
  streams_.Attach(device, &core_.bindings());
  renders_.Attach(device, &core_.bindings());
  patterns_.Attach(device, &core_.bindings());
  buffers_.Attach(device);
  frame_textures_.Init(&textures_, &targets_, &streams_, &renders_, &patterns_);
  if (!rect_clear_.Init(device) || !depth_resolve_.Init(device) || !overlay_.Init(device, core_.bindings())) {
    Stop();
    return false;
  }
  fade_smooth_.Init(device);  // without it faded models keep their checker (logged)
  smaa_.Init(device);  // without it the Anti-aliasing option's SMAA draws nothing (logged)
  for (Frame& frame : frames_) {
    frame.Clear();
  }
  taken_ = {};
  queue_.clear();
  texture_requests_.clear();
  stopping_ = false;
  stats_ = {};
  device->TakePipelineWaits();  // the start's own pipelines are not a frame's wait
  device->DetachThread();  // the render thread takes the device (OpenGL's context) from here
  thread_ = std::thread([this, start = options.thread_start] {
    if (start) start();
    profile::FileTimesInto(profile::FrameStat::kRenderFiles);
    RenderThread();
  });
  return true;
}

void Renderer::Stop() {
  if (thread_.joinable()) {
    {
      std::lock_guard lock(mutex_);
      stopping_ = true;
    }
    changed_.notify_all();
    thread_.join();
    if (core_.started()) {
      core_.device()->AttachThread();  // back from the render thread
    }
  }
  present_again_.reset();
  if (!core_.started()) {
    return;
  }
  CountPipelineWaits();
  const rhi::Device::PipelineWaits workers = core_.device()->TakePipelineWaits();
  LogInfo("renderer: pipelines: {} made on the render thread in {:.1f} ms waited ({} frames waited, the worst {:.1f} ms), {} by the pipeline workers", pipeline_waits_.made_here, pipeline_waits_.ms, pipeline_wait_frames_, pipeline_wait_worst_ms_, workers.made_by_workers);
  core_.device()->WaitIdle();
  shown_ = {};
  cache_.Clear();
  overlay_.Shutdown();
  smaa_.Shutdown();
  fade_smooth_.Shutdown();
  depth_resolve_.Shutdown();
  rect_clear_.Shutdown();
  frame_textures_.Shutdown();
  ray_lighting_.Clear();
  ray_bounce_.Clear();
  ray_direct_.Clear();
  ray_emitters_.Clear();
  light_memory_.clear();
  rays_.Clear();
  buffers_.Detach();
  patterns_.Detach();
  renders_.Detach();
  streams_.Detach();
  textures_.Detach();
  targets_.Shutdown();
  for (Frame& frame : frames_) {
    frame.Clear();
  }
  core_.Stop();
}

Frame& Renderer::BeginFrame(const FrameSetup& setup) {
  std::unique_lock lock(mutex_);
  {
    DETIP_ZONE("wait for a free frame");
    const profile::FrameStatScope stat(profile::FrameStat::kBeginFrameWait);
    changed_.wait(lock, [this] { return !taken_[0] || !taken_[1]; });
  }
  const size_t index = taken_[0] ? 1 : 0;
  taken_[index] = true;
  Frame& frame = frames_[index];
  frame.Clear();
  frame.setup_ = setup;
  frame.offscreen_ = std::move(carried_offscreen_);
  carried_offscreen_.clear();
  return frame;
}

Pass& Renderer::BeginPass(Frame& frame, PassId pass, const View& view, uint32_t producer) {
  Pass& slot = frame.passes_[size_t(pass)][producer % Frame::kProducers];
  slot.view_ = view;
  slot.begun_ = true;
  return slot;
}

Pass& Renderer::JoinPass(Frame& frame, PassId pass, uint32_t producer) {
  Pass& slot = frame.passes_[size_t(pass)][producer % Frame::kProducers];
  slot.begun_ = true;
  return slot;
}

Pass& Renderer::BeginOffscreen(Frame& frame, const Offscreen& target, const View& view) {
  Frame::OffscreenPass& offscreen = frame.offscreen_.emplace_back();
  offscreen.target = target;
  offscreen.pass.view_ = view;
  offscreen.pass.begun_ = true;
  return offscreen.pass;
}

void Renderer::EndFrame(Frame& frame) {
  {
    std::lock_guard lock(mutex_);
    frame_reads_[&frame == &frames_[0] ? 0 : 1] = std::move(read_front_);
    read_front_ = nullptr;
    if (!frame.held_) {  // a held frame draws no scene to read; the ask waits for the next
      frame_scene_reads_[&frame == &frames_[0] ? 0 : 1] = std::move(read_scene_);
      read_scene_ = nullptr;
    }
    std::ranges::move(read_textures_, std::back_inserter(frame_texture_reads_[&frame == &frames_[0] ? 0 : 1]));
    read_textures_.clear();
    queue_.push_back(&frame);
  }
  changed_.notify_all();
}

void Renderer::DropFrame(Frame& frame) {
  {
    std::lock_guard lock(mutex_);
    // An offscreen pass draws into a texture that outlives the frame (the console ran those draws whether the frame was
    // shown or not), so it goes to the next frame begun.
    for (Frame::OffscreenPass& offscreen : frame.offscreen_) {
      carried_offscreen_.push_back(std::move(offscreen));
    }
    frame.Clear();
    taken_[&frame == &frames_[0] ? 0 : 1] = false;
  }
  changed_.notify_all();
}

void Renderer::LoadTexture(TextureId texture) {
  textures_.Prefetch(texture);
  std::lock_guard lock(mutex_);
  texture_requests_.push_back({texture, true});
}

void Renderer::ReleaseTexture(TextureId texture) {
  std::lock_guard lock(mutex_);
  texture_requests_.push_back({texture, false});
}

void Renderer::PresentAgain(uint32_t width, uint32_t height, float shown_aspect) {
  {
    std::lock_guard lock(mutex_);
    present_again_ = FrameSize{width, height, shown_aspect};
  }
  changed_.notify_all();
}

void Renderer::ReadFront(std::function<void(std::optional<rhi::ReadImage>)> done) {
  std::lock_guard lock(mutex_);
  read_front_ = std::move(done);
}

void Renderer::ReadScene(std::function<void(std::optional<rhi::ReadImage>)> done) {
  std::lock_guard lock(mutex_);
  read_scene_ = std::move(done);
}

void Renderer::ReadRenderTexture(TextureId texture, ReadTextureDone done) {
  std::lock_guard lock(mutex_);
  read_textures_.push_back({texture, std::move(done)});
}

bool Renderer::deferred_available() const {
  const rhi::Device* device = core_.device();
  if (device == nullptr || device->driver() == rhi::Driver::kOpenGL43 || device->driver() == rhi::Driver::kOpenGL33) {
    return false;
  }
  constexpr uint8_t kUsage = rhi::kUsageSampled | rhi::kUsageColourTarget;
  return device->Supports(rhi::Format::kRGBA16Float, rhi::TextureType::k2D, kUsage) && device->Supports(rhi::Format::kRG11B10Float, rhi::TextureType::k2D, kUsage);
}

bool Renderer::ChooseDeferred() {
  const uint32_t flip = deferred_flip_.load(std::memory_order_relaxed);
  const bool wanted = flip != 0 ? (core_.frame() / flip) % 2 == 1 : deferred_wanted_.load(std::memory_order_relaxed);
  bool deferred = wanted && !deferred_failed_ && deferred_available();
  if (deferred && !targets_.SetDeferred(true)) {
    LogError("deferred: the G-buffer could not be made; the frame is drawn forward");
    deferred_failed_ = true;
    deferred = false;
  }
  // The path's pipelines are made ahead over the first frames it is asked for on a device, which still draw forward
  // (WarmDeferred), so the switch never waits on them.
  deferred_warming_ = deferred && deferred_warm_device_ != core_.device();
  if (deferred_warming_) {
    deferred = false;
  }
  if (deferred || deferred_warming_) {
    forward_frames_ = 0;
  } else if (targets_.deferred() && ++forward_frames_ >= kDeferredRelease) {
    targets_.SetDeferred(false);
  }
  if (deferred != deferred_frame_ && flip == 0) {
    LogInfo("renderer: the opaque pass is drawn {}", deferred ? "the deferred way" : "forward");
  }
  deferred_frame_ = deferred;
  return deferred;
}

void Renderer::WarmDeferred(rhi::CommandList* commands, const FrameSetup& setup) {
  DETIP_ZONE("render deferred warm");
  const auto start = std::chrono::steady_clock::now();
  const Target main = Target::kMain;
  frame::FrameContext fill = Context(commands, setup);
  fill.pass = PassId::kOpaque;
  fill.colour_count = uint32_t(std::size(kGBufferTargets));
  fill.depth = Target::kMainDepth;
  fill.pass_targets = targets_.Pass(kGBufferTargets, Target::kMainDepth);
  frame::FrameContext light = Context(commands, setup);
  light.pass = PassId::kOpaque;
  light.colours = {main, Target::kCount};
  light.colour_count = 1;
  light.pass_targets = targets_.Pass(std::span(&main, 1), Target::kCount);
  // Every pipeline the path needs is handed to the pipeline workers (rhi.h, RequestPipeline), asked for again each frame
  // until all are made, so no frame waits on a driver compiling one. On a backend that makes pipelines only on its own
  // thread they are made here, all in the first frame.
  bool lighting_pending = false;
  bool ground_pending = false;
  bool race_pending = false;
  const bool made = deferred::WarmLighting(light, &lighting_pending) && terrain::WarmGroundGBufferPipeline(fill, &ground_pending) && race::WarmGBufferPipelines(fill, &race_pending);
  const uint32_t left = models::WarmGBufferPipelines(fill) + uint32_t(lighting_pending) + uint32_t(ground_pending) + uint32_t(race_pending);
  ++warm_frames_;
  warm_most_ms_ = std::max(warm_most_ms_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
  if (!made) {
    LogError("deferred: its pipelines could not be made; frames are drawn forward");
    deferred_failed_ = true;
  } else if (left == 0) {
    deferred_warm_device_ = core_.device();
    LogInfo("deferred: its pipelines made ahead over {} frames drawn forward, at most {:.1f} ms a frame asking for them", warm_frames_, warm_most_ms_);
  }
  if (!made || left == 0) {
    deferred_warming_ = false;
    warm_frames_ = 0;
    warm_most_ms_ = 0.0;
  }
}

bool Renderer::BuildRays(rhi::CommandList* commands, const std::array<Pass, Frame::kProducers>& producers) {
  if (!ray_tracing_wanted_.load(std::memory_order_relaxed) || !ray_tracing_available()) {
    rays_.Clear();
    return false;
  }
  ray_gather_.Clear();
  for (const Pass& pass : producers) {
    for (const std::shared_ptr<const Work>& work : pass.works_) {
      work->GatherRays(ray_gather_);
    }
  }
  // The shadow passes' casters, for the ray traced shadows of what stands outside the view (and the sun's shadow on what
  // the bounce's and the reflections' rays hit, and what the reflections see out of view, and the glowing things the ray traced lights trace toward).
  if (recording_frame_ != nullptr && (quality::RayShadows() > 0.0f || quality::RayBounce() > 0.0f || quality::RayReflectionsMode() != quality::RayReflections::kOff || quality::RayLights() > 0.0f)) {
    ray_gather_.BeginCasters();
    for (const PassId id : {PassId::kSunShadow0, PassId::kSunShadow1, PassId::kCubeShadow, PassId::kScreenMask}) {
      for (const Pass& pass : recording_frame_->passes_[size_t(id)]) {
        for (const std::shared_ptr<const Work>& work : pass.works_) {
          work->GatherRays(ray_gather_);
        }
      }
    }
  }
  // What glows but the ray scene does not hold, for the emitters alone (docs/native_sdl_raytracing.md 19): the cursor's
  // tops and the glowing particles of the main scene's passes, each placed through its pass's camera.
  if (recording_frame_ != nullptr && (quality::RayBounce() > 0.0f || quality::RayLights() > 0.0f)) {
    for (const PassId id : {PassId::kOpaque, PassId::kSceneEffects0, PassId::kParticlesBeforeCopy, PassId::kTransparent, PassId::kParticlesAfterCopy}) {
      for (const Pass& pass : recording_frame_->passes_[size_t(id)]) {
        for (const std::shared_ptr<const Work>& work : pass.works_) {
          work->GatherGlow(ray_gather_, pass.view());
        }
      }
    }
  }
  return rays_.Build(commands, core_.device(), buffers_, frame_textures_, ray_gather_, core_.frame());
}

void Renderer::RecordOpaqueDeferred(rhi::CommandList* commands, const FrameSetup& setup, const frame::ScriptStep& step, const std::array<Pass, Frame::kProducers>& producers, uint64_t& recorded, uint64_t& dropped) {
  const auto began = std::chrono::steady_clock::now();
  for (const frame::ScriptCopy& copy : step.copies_before) {
    RunCopy(commands, copy);
  }
  const Target main = step.colours[0];
  lights_.Clear();
  const bool rays = BuildRays(commands, producers);
  // The frame's emitters, the glowing triangles the bounce and the ray traced lights light from
  // (docs/native_sdl_raytracing.md 18).
  if (!rays || (quality::RayBounce() <= 0.0f && quality::RayLights() <= 0.0f)) {
    ray_emitters_.Clear();
  } else {
    ray_emitters_.Build(commands, core_.device(), buffers_, frame_textures_, ray_gather_, rays_);
  }
  // The ray traced reflections' structures, for the draws of this step and the steps after it that reflect.
  if (rays) {
    frame::FrameContext keep = Context(commands, setup);
    raytracing::KeepReflections(keep, rays_, quality::RayReflectionsMode());
  }

  // 0. The records before the first that may fill the G-buffer (a backdrop the scene draws first, behind everything):
  // drawn forward first with the step's clears, in their order, as the forward path draws them. The fill is then depth
  // tested against them and the lighting, which writes only what the fill wrote, keeps them under it.
  const std::vector<std::pair<const Pass*, const Work*>> leading = [&] {
    std::vector<std::pair<const Pass*, const Work*>> found;
    for (const Pass& pass : producers) {
      for (const std::shared_ptr<const Work>& work : pass.works_) {
        if (work->MayFillGBuffer()) {
          return found;
        }
        found.push_back({&pass, work.get()});
      }
    }
    return std::vector<std::pair<const Pass*, const Work*>>{};  // nothing fills: every record waits for step 3
  }();
  if (!leading.empty()) {
    frame::FrameContext first = Context(commands, setup);
    first.pass = step.pass;
    first.colours = step.colours;
    first.colour_count = step.colour_count;
    first.depth = step.depth;
    first.pass_targets = targets_.Pass(std::span(step.colours.data(), step.colour_count), step.depth);
    first.width = targets_.Width(main);
    first.height = targets_.Height(main);
    rhi::RenderPassDesc begin_first = first.pass_targets;
    for (const frame::ScriptClear& clear : step.clears) {
      if (clear.target == step.depth) {
        begin_first.depth.load = rhi::LoadOp::kClear;
        begin_first.depth.clear_depth = clear.depth;
        begin_first.depth.stencil_load = rhi::LoadOp::kClear;
        begin_first.depth.clear_stencil = clear.stencil;
      }
      for (uint32_t i = 0; i < step.colour_count; ++i) {
        if (clear.target == step.colours[i]) {
          const float* c = clear.scene_colour ? setup.clear_colour : clear.colour;
          begin_first.colours[i].load = rhi::LoadOp::kClear;
          begin_first.colours[i].clear = {c[0], c[1], c[2], c[3]};
        }
      }
    }
    commands->BeginRenderPass(begin_first);
    first.pass_serial = commands->render_pass_serial();
    for (const auto& [pass, work] : leading) {
      first.view = &pass->view_;
      if (work->Record(first)) {
        ++recorded;
      } else {
        ++dropped;
      }
    }
    commands->EndRenderPass();
  }

  // 1. The fill: the G-buffer cleared (a pixel no draw writes keeps flags 0, which the lighting leaves alone) and the
  // depth with the step's own clear, or kept from step 0. A record left with draws of no G-buffer form waits for step 3.
  frame::FrameContext fill = Context(commands, setup);
  fill.pass = step.pass;
  fill.colour_count = uint32_t(std::size(kGBufferTargets));
  fill.depth = step.depth;
  fill.pass_targets = targets_.Pass(kGBufferTargets, step.depth);
  fill.width = targets_.Width(main);
  fill.height = targets_.Height(main);
  fill.lights = &lights_;
  rhi::RenderPassDesc begin = fill.pass_targets;
  for (uint32_t i = 0; i < begin.colour_count; ++i) {
    begin.colours[i].load = rhi::LoadOp::kClear;
    begin.colours[i].clear = {0.0f, 0.0f, 0.0f, 0.0f};
  }
  for (const frame::ScriptClear& clear : step.clears) {
    if (clear.target == step.depth && leading.empty()) {
      begin.depth.load = rhi::LoadOp::kClear;
      begin.depth.clear_depth = clear.depth;
      begin.depth.stencil_load = rhi::LoadOp::kClear;
      begin.depth.clear_stencil = clear.stencil;
    }
  }
  struct Left {
    const Pass* pass;
    const Work* work;
  };
  std::vector<Left> left;
  uint32_t filled = 0;             // records drawn whole by the fill
  const View* lit_view = nullptr;  // the camera the first record lit through the table drew with
  commands->BeginRenderPass(begin);
  fill.pass_serial = commands->render_pass_serial();
  size_t skip = leading.size();  // step 0's records, in their order at the start
  for (const Pass& pass : producers) {
    fill.view = &pass.view_;
    for (const std::shared_ptr<const Work>& work : pass.works_) {
      if (skip > 0) {
        --skip;
        continue;
      }
      const uint32_t rows = lights_.count();
      if (work->RecordGBuffer(fill)) {
        left.push_back({&pass, work.get()});
      } else {
        ++recorded;
        ++filled;
      }
      if (lit_view == nullptr && lights_.count() > rows) {
        lit_view = &pass.view_;
      }
    }
  }
  commands->EndRenderPass();

  // 2. The lighting into the scene's colour, cleared to the scene's clear colour first (or holding step 0's records).
  frame::FrameContext light = Context(commands, setup);
  light.pass = step.pass;
  light.colours = {main, Target::kCount};
  light.colour_count = 1;
  light.pass_targets = targets_.Pass(std::span(&main, 1), Target::kCount);
  light.width = targets_.Width(main);
  light.height = targets_.Height(main);
  rhi::RenderPassDesc begin_light = light.pass_targets;
  begin_light.colours[0].load = rhi::LoadOp::kClear;
  begin_light.colours[0].clear = {setup.clear_colour[0], setup.clear_colour[1], setup.clear_colour[2], setup.clear_colour[3]};
  for (const frame::ScriptClear& clear : step.clears) {
    if (clear.target == main && !clear.scene_colour) {
      begin_light.colours[0].clear = {clear.colour[0], clear.colour[1], clear.colour[2], clear.colour[3]};
    }
  }
  if (!leading.empty()) {
    begin_light.colours[0].load = rhi::LoadOp::kLoad;
  }
  // The improved lighting's point lights the fill gathered (none unless it is on), with the lights of glowing things whose
  // models went off the view (deferred/deferred_light_memory.h), binned through the lit camera for the lighting and the
  // grass shells of the forward step.
  const rhi::Buffer* point_lights = nullptr;
  if (lit_view != nullptr) {
    if (quality::RayLights() <= 0.0f) {
      light_memory_[uint32_t(step.pass)].Recall(*lit_view, core_.frame(), lights_);  // none with the ray traced lights (AddLights)
    }
    light.view = lit_view;
    point_lights = deferred::BuildPointLights(light, *lit_view, lights_);
  }
  // With improved lights or the ray traced bounce, the fills' depth before the forward step draws over it, for the night's
  // glow.
  if (!lights_.points().empty() || (rays && quality::RayBounce() > 0.0f)) {
    deferred::KeepFillDepth(light);
  }
  // The ray traced lighting, when the frame traces rays and an option asks for it (docs/native_sdl_raytracing.md 12):
  // traced and gathered for the lighting to read, then, with shadows, their sun shadow drawn into the screen mask for
  // the grass shells the forward step draws.
  deferred::RayLightInputs ray_inputs;
  raytracing::RayLightingOptions ray_options{quality::RayShadows(), quality::RayOcclusion()};
  if (const float* fade = ray_gather_.shadow_fade()) {
    std::copy_n(fade, 4, ray_options.shadow_fade);
  }
  if (!rays || !ray_options.any()) {
    ray_lighting_.Clear();
  } else if (lit_view != nullptr && ray_lighting_.Record(light, *lit_view, lights_, point_lights, rays_, ray_options, &ray_inputs) && ray_inputs.shadows) {
    constexpr Target kMask = Target::kScreenMask;
    frame::FrameContext mask = Context(commands, setup);
    mask.pass = step.pass;
    mask.colours = {kMask, Target::kCount};
    mask.colour_count = 1;
    mask.pass_targets = targets_.Pass(std::span(&kMask, 1), Target::kCount);
    mask.width = targets_.Width(kMask);
    mask.height = targets_.Height(kMask);
    mask.view = lit_view;
    ray_lighting_.RecordScreenMask(mask, *lit_view);
    if (commands->in_render_pass()) {
      commands->EndRenderPass();
    }
  }
  // The ray traced bounce (docs/native_sdl_raytracing.md 13): its probes traced and read at the frame's pixels, for the
  // lighting and the night's glow.
  const raytracing::RayBounceOptions bounce_options{quality::RayBounce(), quality::RayLights()};
  if (!rays || bounce_options.strength <= 0.0f) {
    ray_bounce_.Clear();
  } else if (lit_view != nullptr) {
    ray_bounce_.Record(light, *lit_view, lights_, rays_, ray_emitters_.emitters(), bounce_options, &ray_inputs);
  }
  // The ray traced lights (docs/native_sdl_raytracing.md 17 and 18): the emitters' light at the frame's pixels, for the
  // lighting pass, in the point lights' place, and the night's glow.
  const raytracing::RayDirectOptions direct_options{quality::RayLights()};
  if (!rays || direct_options.strength <= 0.0f) {
    ray_direct_.Clear();
  } else if (lit_view != nullptr) {
    ray_direct_.Record(light, *lit_view, rays_, ray_emitters_.emitters(), direct_options, &ray_inputs);
  }
  commands->BeginRenderPass(begin_light);
  light.pass_serial = commands->render_pass_serial();
  if (lit_view != nullptr) {
    deferred::RecordLighting(light, *lit_view, lights_, point_lights, ray_inputs);
  }
  commands->EndRenderPass();
  if (lit_view != nullptr) {
    debug_view_.AfterLighting(light, *lit_view, lights_, point_lights, ray_inputs, main);
  }
  if (!point_lights_logged_ && !lights_.points().empty()) {
    LogInfo("deferred: the first frame with the improved lighting's point lights: {}", lights_.points().size());
    point_lights_logged_ = true;
  }

  // 3. What the fill left, drawn forward over the lit scene, tested against the fill's depth.
  frame::FrameContext rest = Context(commands, setup);
  rest.pass = step.pass;
  rest.colours = step.colours;
  rest.colour_count = step.colour_count;
  rest.depth = step.depth;
  rest.pass_targets = targets_.Pass(std::span(step.colours.data(), step.colour_count), step.depth);
  rest.width = targets_.Width(main);
  rest.height = targets_.Height(main);
  rest.lights = &lights_;
  rest.deferred_remainder = true;
  // The point lights for the grass shells' Lit entries, which also bring the ray traced bounce when it ran.
  rest.point_lights = lights_.points().empty() && raytracing::FrameBounceOf(light).probes == nullptr ? nullptr : point_lights;
  commands->BeginRenderPass(rest.pass_targets);
  rest.pass_serial = commands->render_pass_serial();
  for (const Left& entry : left) {
    rest.view = &entry.pass->view_;
    if (entry.work->Record(rest)) {
      ++recorded;
    } else {
      ++dropped;
    }
  }
  commands->EndRenderPass();
  debug_view_.AfterOpaque(rest, main);
  // The ray tracing check, when one is due: rays through the scene's structures against the depth the step drew.
  if (rays) {
    frame::FrameContext check = Context(commands, setup);
    check.pass = step.pass;
    check.width = fill.width;
    check.height = fill.height;
    check.view = lit_view != nullptr ? lit_view : &producers[0].view_;
    rays_.RecordCheck(check, *check.view, core_.frame());
  }
  for (const frame::ScriptCopy& copy : step.copies_after) {
    RunCopy(commands, copy);
  }
  if (!deferred_logged_ && lights_.count() != 0) {
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    LogInfo("deferred: the first lit frame filled {} records whole, left {} with forward draws, {} light rows, {} rooms; its opaque step recorded in {:.1f} ms", filled, left.size(), lights_.count(), lights_.room_count(), ms);
    deferred_logged_ = true;
  }
  if (!deferred_rooms_logged_ && lights_.room_count() != 0) {
    LogInfo("deferred: the first frame lit by rooms: {} rooms, {} light rows", lights_.room_count(), lights_.count());
    deferred_rooms_logged_ = true;
  }
}

void Renderer::SetVsync(bool vsync) {
  core_.SetVsync(vsync);
}

void Renderer::SetPipelineDeferral(bool on) {
  pipeline_deferral_.store(on, std::memory_order_relaxed);
}

void Renderer::CountPipelineWaits() {
  const rhi::Device::PipelineWaits waits = core_.device()->TakePipelineWaits();
  DETIP_PLOT("pipeline wait us", waits.ms * 1000.0);
  if (waits.ms <= 0.0) {
    return;
  }
  pipeline_waits_.ms += waits.ms;
  pipeline_waits_.made_here += waits.made_here;
  ++pipeline_wait_frames_;
  pipeline_wait_worst_ms_ = std::max(pipeline_wait_worst_ms_, waits.ms);
}

void Renderer::SetGammaRamp(const frame::GammaRamp& ramp) {
  std::lock_guard lock(mutex_);
  gamma_ = ramp;
}

Renderer::Stats Renderer::stats() const {
  std::lock_guard lock(mutex_);
  return stats_;
}

void Renderer::RenderThread() {
  core_.device()->AttachThread();
  RecordFrames();
  core_.device()->DetachThread();
}

void Renderer::RecordFrames() {
  for (;;) {
    Frame* frame = nullptr;
    std::optional<FrameSize> again;
    {
      std::unique_lock lock(mutex_);
      changed_.wait(lock, [this] { return stopping_ || !queue_.empty() || present_again_; });
      if (!queue_.empty()) {
        // A frame presents at the surface's size itself, so it takes the place of a present again asked for before it.
        frame = queue_.front();
        queue_.pop_front();
        present_again_.reset();
      } else if (stopping_) {
        return;  // every queued frame recorded
      } else {
        again = present_again_;
        present_again_.reset();
      }
    }
    if (again) {
      RecordPresentAgain(*again);
      continue;
    }
    RecordFrame(*frame);
    {
      std::lock_guard lock(mutex_);
      frame->Clear();
      taken_[frame == &frames_[0] ? 0 : 1] = false;
    }
    changed_.notify_all();
  }
}

void Renderer::PresentWithOverlay(const frame::FrontImage& front, const overlay::OverlayFrame* overlay) {
  DETIP_ZONE("render present");
  const profile::FrameStatScope stat(profile::FrameStat::kRenderPresent);
  core_.Present(front, [&](rhi::CommandList* commands, const rhi::RenderPassDesc& target, uint32_t width, uint32_t height) {
    if (overlay) {
      overlay_.Draw(commands, target, width, height, *overlay, false, frame_textures_);
    }
  });
}

void Renderer::RecordPresentAgain(const FrameSize& size) {
  // The targets are made at the new size for the frames to come. The image shown is the last frame's front image, held
  // by shown_ apart from the targets, so it outlives them; its overlay's images were applied when it was first shown.
  targets_.Resize(size.width, size.height);
  const frame::FrontImage front{shown_.front.get(), shown_.width, shown_.height, size.shown_aspect > 0.0f ? size.shown_aspect : shown_.aspect};
  PresentWithOverlay(front, shown_.overlay.get());
  std::lock_guard lock(mutex_);
  stats_.frames = core_.frame();
}

bool Renderer::Redraws(PassId pass) const {
  if (recording_frame_ == nullptr || pass >= PassId::kCount) {
    return false;
  }
  for (const Pass& producer : recording_frame_->passes_[size_t(pass)]) {
    if (!producer.works_.empty()) {
      return producer.works_.front()->DrawsWhole();
    }
  }
  return false;
}

bool Renderer::StillClear(PassId pass, bool has_work) {
  if (pass != PassId::kSunShadow0 && pass != PassId::kSunShadow1 && pass != PassId::kCubeShadow && pass != PassId::kReflection) {
    return false;
  }
  const uint64_t left = std::exchange(cleared_[size_t(pass)], has_work ? 0 : targets_.made());
  return !has_work && left == targets_.made();
}

bool Renderer::ReadsSceneCopy() const {
  if (deferred_frame_ || debug_view_.active() || recording_frame_ == nullptr) {
    return true;
  }
  const auto reads = [](const Pass& pass) { return std::ranges::any_of(pass.works_, [](const std::shared_ptr<const Work>& work) { return work->ReadsSceneCopy(); }); };
  return std::ranges::any_of(recording_frame_->passes_, [&](const auto& producers) { return std::ranges::any_of(producers, reads); });
}

void Renderer::RunCopy(rhi::CommandList* commands, const frame::ScriptCopy& copy) {
  const Target from = copy.from, to = copy.to;
  if (from >= Target::kCount || to >= Target::kCount) {
    return;
  }
  if (copy.kind == frame::CopyKind::kWhereRead && !ReadsSceneCopy()) {
    return;
  }
  // The Deferred Pass option's views read every target after the frame's passes, so each keeps its own picture then.
  if (copy.kind != frame::CopyKind::kCopy && copy.kind != frame::CopyKind::kWhereRead && !debug_view_.active() && (copy.kind == frame::CopyKind::kHandOver || Redraws(copy.redraw))) {
    if (copy.kind != frame::CopyKind::kUnderRedraw) {
      targets_.Trade(from, to);
    }
    return;
  }
  rhi::Texture* source = targets_.Texture(from);
  rhi::Texture* destination = targets_.Texture(to);
  if (frame::FrameTargets::Spec(from).depth) {
    depth_resolve_.Draw(commands, source, destination, 0, 0, int32_t(targets_.Width(to)), int32_t(targets_.Height(to)));
    return;
  }
  commands->CopyTexture({destination}, {source});
}

void Renderer::CopySceneForRead(rhi::CommandList* commands) {
  rhi::Texture* const post = targets_.Texture(Target::kPost);
  if (post == nullptr) {
    return;
  }
  rhi::TextureDesc desc;
  desc.width = targets_.Width(Target::kPost);
  desc.height = targets_.Height(Target::kPost);
  desc.format = frame::FrameTargets::Spec(Target::kPost).format;
  desc.usage = rhi::kUsageSampled | rhi::kUsageColourTarget;
  desc.name = "scene read";
  scene_copy_ = core_.device()->CreateTexture(desc);
  if (scene_copy_) {
    commands->CopyTexture({scene_copy_.get()}, {post});
  }
}

frame::FrameContext Renderer::Context(rhi::CommandList* commands, const FrameSetup& setup) {
  frame::FrameContext context;
  context.device = core_.device();
  context.commands = commands;
  context.frame = core_.frame();
  context.display_aspect = setup.display_aspect;
  context.bindings = &core_.bindings();
  context.textures = &frame_textures_;
  context.targets = &targets_;
  context.rect_clear = &rect_clear_;
  context.depth_resolve = &depth_resolve_;
  context.cache = &cache_;
  context.buffers = &buffers_;
  return context;
}

// Each group's records drawn again, only their draws of the group, over black and again over white, against the scene's
// depth (loaded; nothing after the UI step's start reads it), in the forward passes' order; as the UI step begins, so its
// single pass view and Debug read them.
void Renderer::RecordDrawGroups(rhi::CommandList* commands, const FrameSetup& setup, const Frame& frame) {
  static constexpr PassId kForwardPasses[] = {PassId::kOpaque, PassId::kSceneEffects0, PassId::kParticlesBeforeCopy, PassId::kTransparent, PassId::kParticlesAfterCopy};
  const uint32_t wanted = debug_view_.DrawGroupsWanted();
  rhi::Texture* depth = targets_.Texture(Target::kMainDepth);
  if (wanted == 0 || depth == nullptr) {
    return;
  }
  for (uint32_t drawing = 0; drawing < 2 * kDrawGroupCount; ++drawing) {
    const uint32_t group = 1u << (drawing / 2);
    const bool over_white = drawing % 2 == 1;
    if ((wanted & group) == 0) {
      continue;
    }
    frame::FrameContext context = Context(commands, setup);
    frame::FrameTarget* target = debug_view_.DrawGroupTarget(context, group, over_white, Target::kMain);
    if (target == nullptr) {
      continue;
    }
    context.colours = {Target::kMain, Target::kCount};
    context.colour_count = 1;
    context.depth = Target::kMainDepth;
    context.pass_targets = target->Pass();
    context.pass_targets.depth.texture = depth;
    context.width = targets_.Width(Target::kMain);
    context.height = targets_.Height(Target::kMain);
    context.draw_groups = group;
    context.point_lights = debug_view_.point_lights();
    rhi::RenderPassDesc begin = context.pass_targets;
    begin.colours[0].load = rhi::LoadOp::kClear;
    begin.colours[0].clear = over_white ? std::array<float, 4>{1.0f, 1.0f, 1.0f, 1.0f} : std::array<float, 4>{0.0f, 0.0f, 0.0f, 1.0f};
    commands->BeginRenderPass(begin);
    context.pass_serial = commands->render_pass_serial();
    bool drew = false;
    for (const PassId id : kForwardPasses) {
      context.pass = id;
      for (const Pass& pass : frame.passes_[size_t(id)]) {
        context.view = &pass.view_;
        for (const std::shared_ptr<const Work>& work : pass.works_) {
          if ((work->DrawGroups() & group) != 0) {
            work->Record(context);
            drew = true;
          }
        }
      }
    }
    if (commands->in_render_pass()) {
      commands->EndRenderPass();
    }
    if (drew) {
      debug_view_.DrewGroup(group);
    }
  }
}

void Renderer::SmoothFaded(rhi::CommandList* commands, const FrameSetup& setup, const Frame& frame) {
  const auto& producers = frame.passes_[size_t(PassId::kOpaque)];
  const bool any = std::any_of(producers.begin(), producers.end(), [](const Pass& pass) { return std::any_of(pass.works_.begin(), pass.works_.end(), [](const std::shared_ptr<const Work>& work) { return work->Faded(); }); });
  if (!any) {
    return;
  }
  // The faded models again, alone, against the scene's depth: what is left of them is the pixels they show at.
  frame::FrameContext context = Context(commands, setup);
  context.pass = PassId::kOpaque;
  context.colours = {Target::kMain, Target::kCount};
  context.colour_count = 1;
  context.depth = Target::kMainDepth;
  context.width = targets_.Width(Target::kMain);
  context.height = targets_.Height(Target::kMain);
  frame::FrameTarget* marks = fade_smooth_.Marks(context, context.width, context.height);
  rhi::Texture* depth = targets_.Texture(Target::kMainDepth);
  if (marks == nullptr || depth == nullptr) {
    return;
  }
  context.pass_targets = marks->Pass();
  context.pass_targets.depth.texture = depth;
  rhi::RenderPassDesc begin = marks->ClearPass({0.0f, 0.0f, 0.0f, 0.0f});
  begin.depth.texture = depth;
  commands->BeginRenderPass(begin);
  context.pass_serial = commands->render_pass_serial();
  for (const Pass& pass : producers) {
    context.view = &pass.view_;
    for (const std::shared_ptr<const Work>& work : pass.works_) {
      if (work->Faded()) {
        work->Record(context);
      }
    }
  }
  if (commands->in_render_pass()) {
    commands->EndRenderPass();
  }
  fade_smooth_.Apply(context, targets_.Texture(Target::kPost));
}

void Renderer::RecordOffscreen(rhi::CommandList* commands, const FrameSetup& setup, const Offscreen& target, const Pass& pass, uint64_t& recorded, uint64_t& dropped) {
  rhi::RenderPassDesc targets;
  if (!renders_.Pass(target.texture, target.face, &targets)) {
    dropped += pass.works_.size();
    return;
  }
  // The colour cleared when asked, the depth to 0 (the reversed depth the models draw with).
  rhi::RenderPassDesc begin = targets;
  if (target.clear) {
    begin.colours[0].load = rhi::LoadOp::kClear;
    begin.colours[0].clear = {target.clear_colour[0], target.clear_colour[1], target.clear_colour[2], target.clear_colour[3]};
  }
  begin.depth.load = rhi::LoadOp::kClear;
  begin.depth.clear_depth = 0.0f;
  begin.depth.stencil_load = rhi::LoadOp::kClear;
  begin.depth.clear_stencil = 0;
  commands->BeginRenderPass(begin);

  frame::FrameContext context = Context(commands, setup);
  context.pass = PassId::kCount;
  context.colour_count = 1;  // the render texture, which is no named target (colours stay kCount)
  context.pass_targets = targets;
  context.pass_serial = commands->render_pass_serial();
  // The texture, or the part of it from its top left corner the view's viewport covers (a rectangle resolved into it).
  const View& view = pass.view_;
  const bool part = view.viewport.width > 0.0f && view.viewport.height > 0.0f;
  context.width = std::min(renders_.Width(target.texture), part ? uint32_t(view.viewport.x + view.viewport.width) : UINT32_MAX);
  context.height = std::min(renders_.Height(target.texture), part ? uint32_t(view.viewport.y + view.viewport.height) : UINT32_MAX);
  context.view = &view;
  for (const std::shared_ptr<const Work>& work : pass.works_) {
    if (work->Record(context)) {
      ++recorded;
    } else {
      ++dropped;
    }
  }
  commands->EndRenderPass();
}

// One step of the frame script: its copies before, its render pass begun with its clears as load operations, its
// records, the pass ended, its copies after.
void Renderer::RecordStep(rhi::CommandList* commands, const FrameSetup& setup, const frame::ScriptStep& step, const std::array<Pass, Frame::kProducers>& producers, uint64_t& recorded, uint64_t& dropped) {
  if (step.pass == PassId::kOpaque && deferred_frame_) {
    RecordOpaqueDeferred(commands, setup, step, producers, recorded, dropped);
    return;
  }
  // The 3D view done with its post effects: the Anti-aliasing option smooths it before the UI draws over it (and before
  // a photo reads it).
  if (step.pass == PassId::kUi && quality::AntiAliasingMode() == quality::AntiAliasing::kSmaa) {
    smaa_.Apply(commands, targets_.Texture(Target::kPost));
  }
  if (step.pass == PassId::kUi && recording_scene_read_) {
    CopySceneForRead(commands);
  }
  // A single pass of the Deferred Pass option, under the UI (after a photo's copy of the scene).
  if (step.pass == PassId::kUi && debug_view_.active()) {
    frame::FrameContext view = Context(commands, setup);
    debug_view_.DrawPass(view);
  }
  for (const frame::ScriptCopy& copy : step.copies_before) {
    RunCopy(commands, copy);
  }
  frame::FrameContext context = Context(commands, setup);
  context.pass = step.pass;
  context.colours = step.colours;
  context.colour_count = step.colour_count;
  context.depth = step.depth;
  context.pass_targets = targets_.Pass(std::span(step.colours.data(), step.colour_count), step.depth);
  const Target size_of = step.colour_count ? step.colours[0] : step.depth;
  context.width = targets_.Width(size_of);
  context.height = targets_.Height(size_of);
  // The sun shadow passes at the Shadow Resolution option (render_quality.h): the game's 1344 texel viewports scaled to
  // the maps' side, and with shadows off the maps only cleared, so every point reading them is lit.
  const bool sunShadow = step.pass == PassId::kSunShadow0 || step.pass == PassId::kSunShadow1;
  const bool cubeShadow = step.pass == PassId::kCubeShadow;
  if (sunShadow) {
    context.viewport_scale = float(context.width) / float(frame::kGameSunShadowSize);
  }
  // The cube shadow's faces likewise: the game's 512 texel faces scaled to the map's.
  if (cubeShadow) {
    context.viewport_scale = float(context.width) / float(frame::kGameCubeShadowFaceSize * frame::kCubeShadowFacesAcross);
  }
  const bool drawn = !(sunShadow || cubeShadow) || quality::Shadows() != quality::ShadowResolution::kOff;
  const bool clears = std::ranges::any_of(step.clears, [](const frame::ScriptClear& clear) { return clear.target < Target::kCount; });
  const bool has_work = drawn && std::ranges::any_of(producers, [](const Pass& pass) { return !pass.works_.empty(); });
  if (!clears && !has_work) {
    for (const frame::ScriptCopy& copy : step.copies_after) {
      RunCopy(commands, copy);
    }
    return;  // nothing to draw: a tiled GPU would read the targets in and write them out for it
  }
  if (StillClear(step.pass, has_work)) {
    return;
  }

  rhi::RenderPassDesc begin = context.pass_targets;
  for (const frame::ScriptClear& clear : step.clears) {
    if (clear.target >= Target::kCount) {
      continue;
    }
    if (clear.target == step.depth) {
      begin.depth.load = rhi::LoadOp::kClear;
      begin.depth.clear_depth = clear.depth;
      begin.depth.stencil_load = rhi::LoadOp::kClear;
      begin.depth.clear_stencil = clear.stencil;
    }
    for (uint32_t i = 0; i < step.colour_count; ++i) {
      if (clear.target == step.colours[i]) {
        const float* c = clear.scene_colour ? setup.clear_colour : clear.colour;
        begin.colours[i].load = rhi::LoadOp::kClear;
        begin.colours[i].clear = {c[0], c[1], c[2], c[3]};
      }
    }
  }
  if (has_work && step.colour_count != 0 && Redraws(step.pass)) {
    begin.colours[0].load = rhi::LoadOp::kDontCare;
    context.first_begin = begin;
  } else {
    commands->BeginRenderPass(begin);
    context.pass_serial = commands->render_pass_serial();
  }
  for (const Pass& pass : drawn ? std::span<const Pass>(producers) : std::span<const Pass>()) {
    context.view = &pass.view_;
    for (const std::shared_ptr<const Work>& work : pass.works_) {
      if (work->Record(context)) {
        ++recorded;
      } else {
        ++dropped;
      }
    }
  }
  if (context.first_begin) {
    context.Resume();  // its clears, which no record has begun it for
  }
  commands->EndRenderPass();
  for (const frame::ScriptCopy& copy : step.copies_after) {
    RunCopy(commands, copy);
  }
}

void Renderer::RecordCompute(rhi::CommandList* commands, const FrameSetup& setup, const Frame& frame) {
  if (!core_.device()->features().compute) {
    return;
  }
  frame::FrameContext context = Context(commands, setup);
  for (const Frame::OffscreenPass& offscreen : frame.offscreen_) {
    for (const std::shared_ptr<const Work>& work : offscreen.pass.works_) {
      work->RecordCompute(context);
    }
  }
  for (const auto& producers : frame.passes_) {
    for (const Pass& pass : producers) {
      for (const std::shared_ptr<const Work>& work : pass.works_) {
        work->RecordCompute(context);
      }
    }
  }
  commands->EndComputePass();
}

void Renderer::RunTextureRequests(rhi::CommandList* commands) {
  std::vector<TextureRequest> requests;
  {
    std::lock_guard lock(mutex_);
    requests.swap(texture_requests_);
  }
  for (const TextureRequest& request : requests) {
    if (request.load) {
      textures_.Load(commands, request.texture);
    } else {
      textures_.Release(request.texture);
    }
  }
}

void Renderer::RecordFrame(Frame& frame) {
  DETIP_ZONE("render record frame");
  const profile::FrameStatScope stat(profile::FrameStat::kRenderRecord);
  const FrameSetup& setup = frame.setup_;
  recording_frame_ = &frame;
  LongFrame parts;
  const uint64_t left_out_before = core_.device()->draws_left_out();
  {
    std::lock_guard lock(mutex_);
    if (gamma_) {
      core_.SetGammaRamp(*gamma_);
      gamma_.reset();
    }
    recording_scene_read_ = std::move(frame_scene_reads_[&frame == &frames_[0] ? 0 : 1]);
    frame_scene_reads_[&frame == &frames_[0] ? 0 : 1] = nullptr;
  }
  rhi::CommandList* commands = nullptr;
  core_.SetGpuTiming(GpuTimingWanted());
  {
    DETIP_ZONE("render begin commands");
    commands = core_.Commands();
  }
  const rhi::CommandList::DrawCounts counts_before = commands ? commands->draw_counts() : rhi::CommandList::DrawCounts{};
  ReportGpuTimes(core_.last_gpu_marks());
  parts.Did("waiting for the GPU");
  {
    DETIP_ZONE("render uploads");
    RunTextureRequests(commands);
    streams_.Upload(commands);
    renders_.Run(commands);
    patterns_.SetLargest(quality::PatternSize());
    patterns_.Run(commands);
    buffers_.Run(commands);
  }
  parts.Did("reading and uploading textures and models");
  core_.Mark(frame::GpuMark::kUploads);
  if (!targets_.Resize(setup.width, setup.height)) {
    core_.Present({});
    return;
  }
  CountPipelineWaits();
  core_.device()->SetPipelineDeferral(pipeline_deferral_.load(std::memory_order_relaxed));
  ChooseDeferred();
  debug_view_.BeginFrame();
  uint64_t recorded = 0, dropped = 0;
  {
    DETIP_ZONE("render compute");
    RecordCompute(commands, setup, frame);
  }
  core_.Mark(frame::GpuMark::kCompute);
  {
    DETIP_ZONE("render offscreen passes");
    for (const Frame::OffscreenPass& offscreen : frame.offscreen_) {
      RecordOffscreen(commands, setup, offscreen.target, offscreen.pass, recorded, dropped);
    }
  }
  parts.Did("compute work and offscreen passes");
  core_.Mark(frame::GpuMark::kOffscreen);
  // A held frame leaves the front image as it is and shows the last frame's again, which outlives a change of the size.
  const bool held = frame.held_ && shown_.front != nullptr;
  for (const frame::ScriptStep& step : frame::FrameScript()) {
    DETIP_ZONE("render pass");
    DETIP_ZONE_TEXT(PassLabel(step.pass));
    if (step.pass == PassId::kUi && debug_view_.active() && !held) {
      RecordDrawGroups(commands, setup, frame);
    }
    if (!held) {
      const uint64_t triangles_before = commands->draw_counts().triangles;
      RecordStep(commands, setup, step, frame.passes_[size_t(step.pass)], recorded, dropped);
      CountTriangles(step.pass, commands->draw_counts().triangles - triangles_before);
    }
    if (step.pass == PassId::kDofFog && !held) {
      SmoothFaded(commands, setup, frame);
    }
    core_.Mark(frame::GpuMark(size_t(frame::GpuMark::kPassFirst) + size_t(step.pass)));
  }
  // Debug of the Deferred Pass option: the passes round the picture, before the overlay's in frame layer (their labels).
  if (debug_view_.active() && !held) {
    frame::FrameContext view = Context(commands, setup);
    debug_view_.DrawMosaic(view);
  }
  debug_view_.EndFrame();
  parts.Did("its passes");
  if (deferred_warming_) {
    WarmDeferred(commands, setup);
  }

  const overlay::OverlayFrame* overlay = frame.overlay_.get();
  if (overlay) {
    overlay_.ApplyImages(commands, *overlay);
    if (overlay->has_in_frame && !held) {
      // The overlay's in frame layer becomes part of the game's frame, before it is presented or read back.
      const Target front_target = Target::kFront;
      const rhi::RenderPassDesc front_pass = targets_.Pass(std::span(&front_target, 1), Target::kCount);
      commands->BeginRenderPass(front_pass);
      overlay_.Draw(commands, front_pass, targets_.Width(Target::kFront), targets_.Height(Target::kFront), *overlay, true, frame_textures_);
      commands->EndRenderPass();
    }
  }
  core_.Mark(frame::GpuMark::kInFrame);
  const rhi::CommandList::DrawCounts& counted = commands->draw_counts();
  profile::FrameStatsCount(profile::FrameCount::kDraws, counted.draws - counts_before.draws);
  profile::FrameStatsCount(profile::FrameCount::kTriangles, counted.triangles - counts_before.triangles);
  if (!held) {
    const float shown_aspect = setup.shown_aspect > 0.0f ? setup.shown_aspect : setup.display_aspect;
    shown_ = {targets_.Shared(Target::kFront), targets_.Width(Target::kFront), targets_.Height(Target::kFront), shown_aspect, nullptr};
  }
  shown_.overlay = frame.overlay_;
  const frame::FrontImage front{shown_.front.get(), shown_.width, shown_.height, shown_.aspect};
  PresentWithOverlay(front, overlay);
  parts.Did("the overlay and presenting");
  rays_.ReadCheck(core_.device());

  std::function<void(std::optional<rhi::ReadImage>)> read_front;
  std::vector<TextureRead> read_textures;
  {
    std::lock_guard lock(mutex_);
    stats_.frames = core_.frame();
    stats_.recorded += recorded;
    stats_.dropped += dropped;
    read_front = std::move(frame_reads_[&frame == &frames_[0] ? 0 : 1]);
    frame_reads_[&frame == &frames_[0] ? 0 : 1] = nullptr;
    read_textures.swap(frame_texture_reads_[&frame == &frames_[0] ? 0 : 1]);
  }
  for (TextureRead& read : read_textures) {
    read.done(core_.device()->ReadTexture(renders_.Texture(read.texture)), core_.device()->draws_left_out() == left_out_before);
  }
  parts.Did("reading pictures back");
  if (read_front) {
    read_front(core_.device()->ReadTexture(shown_.front.get()));
  }
  if (recording_scene_read_) {
    // Copied as the UI pass began; a frame without a UI pass recorded (its targets lost) gives nothing.
    std::optional<rhi::ReadImage> scene;
    if (scene_copy_) {
      scene = core_.device()->ReadTexture(scene_copy_.get());
    }
    std::exchange(recording_scene_read_, nullptr)(std::move(scene));
    scene_copy_ = nullptr;
  }
}

}  // namespace detip::native::render

// The deko3d backend's device (docs/native_rhi.md 7.5): one queue that draws, computes and copies, two frames in flight,
// each recorded into a slot of its own (deko3d_frame.h), and shaders uam has compiled for the console's GPU at build
// time. deko3d has no pipeline objects, no caches to fill and no layouts to track; what it leaves to its caller is
// memory (deko3d_memory.h), barriers (deko3d_commands.h) and the lives of things (deko3d_resources.h).

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <utility>

#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#include "render/render_log.h"
#include "render/rhi/deko3d/deko3d_commands.h"
#include "render/rhi/deko3d/deko3d_convert.h"
#include "render/rhi/deko3d/deko3d_descriptors.h"
#include "render/rhi/deko3d/deko3d_frame.h"
#include "render/rhi/deko3d/deko3d_memory.h"
#include "render/rhi/deko3d/deko3d_resources.h"
#include "render/rhi/deko3d/deko3d_shaders.h"
#include "render/rhi/deko3d/deko3d_swapchain.h"
#include "render/rhi/rhi_backend.h"

namespace detip::native::render::rhi::deko3d {

namespace {

constexpr uint32_t kFrameSlots = 2;
constexpr uint32_t kEmptyBufferBytes = 256;
constexpr uint32_t kReadAlignment = 256;
constexpr uint32_t kInvalidateAll = DkInvalidateFlags_Image | DkInvalidateFlags_Shader | DkInvalidateFlags_Descriptors | DkInvalidateFlags_L2Cache;

// What the checking library (libdeko3dd, debug builds) finds wrong, into the renderer's log. After an error deko3d shows
// it on the console's screen and ends the program.
void OnDebug(void*, const char* context, DkResult result, const char* message) {
  if (result == DkResult_Success) {
    LogWarn("deko3d: {}: {}", context, message);
  } else {
    LogError("deko3d: {}: {} (result {})", context, message, int(result));
  }
}

class DekoDevice final : public Device {
 public:
  DekoDevice(const Surface& surface, const DeviceOptions& options, Driver driver) : Device(options.shader_folder, driver), surface_(surface) {}

  ~DekoDevice() override {
    if (queue_) {
      dkQueueWaitIdle(queue_);
    }
    swapchain_.reset();
    ReleaseCaches();
    if (graveyard_) {
      graveyard_->Close();
    }
    slots_ = {};
    immediate_.reset();
    if (queue_) {
      dkQueueDestroy(queue_);
    }
    descriptors_.reset();
    pools_.reset();
    if (device_) {
      dkDeviceDestroy(device_);
    }
  }

  // The device on the window; false with `why` for the player when it cannot be made.
  bool Create(const DeviceOptions& options, std::string* why) {
    auto* window = static_cast<SDL_Window*>(surface_.NativeHandle().sdl_window);
    void* native_window = window ? SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_SWITCH_NWINDOW_POINTER, nullptr) : nullptr;
    if (!native_window) {
      *why = "the window is not one of the console's";
      return false;
    }
    DkDeviceMaker device_maker;
    dkDeviceMakerDefaults(&device_maker);  // depth from 0 to 1 and the first row at the top, as the shaders have them
    device_maker.cbDebug = OnDebug;
    device_ = dkDeviceCreate(&device_maker);
    if (!device_) {
      *why = "the device could not be made";
      return false;
    }
    pools_ = std::make_unique<MemoryPools>(device_);
    descriptors_ = std::make_unique<DescriptorSets>(pools_->buffers);
    graveyard_ = std::make_shared<Graveyard>(*pools_, *descriptors_);

    DkQueueMaker queue_maker;
    dkQueueMakerDefaults(&queue_maker, device_);
    queue_maker.perWarpScratchMemorySize = kScratchBytesPerWarp;
    queue_ = dkQueueCreate(&queue_maker);
    if (!queue_ || !descriptors_->valid()) {
      *why = "there is not enough memory";
      return false;
    }
    immediate_ = std::make_unique<CommandRecorder>(device_, pools_->host);
    for (auto& slot : slots_) {
      slot = std::make_unique<FrameSlot>(device_, queue_, *pools_);
    }
    if (!MakeEmptyBindings()) {
      *why = "there is not enough memory";
      return false;
    }
    RunNow([this](DkCmdBuf commands) { SetUp(commands); });

    features_.vertex_storage = true;
    features_.indirect_draws = true;
    features_.compute = true;
    features_.ray_queries = false;  // the console's GPU has none
    vsync_.store(options.vsync, std::memory_order_relaxed);
    swapchain_ = std::make_unique<Swapchain>(device_, queue_, pools_->images, native_window);
    return true;
  }

  std::string api_name() const override { return DriverTitle(driver()); }
  std::string adapter_name() const override { return "NVIDIA Tegra X1 (GM20B)"; }
  const char* shader_extension() const override { return "dksh"; }
  bool Supports(Format format, TextureType type, uint8_t usage) const override { return FormatSupports(format, type, usage); }

  TexturePtr CreateTexture(const TextureDesc& desc) override {
    auto texture = Maker().MakeTexture(desc);
    return texture ? Share(std::move(texture), graveyard_) : nullptr;
  }

  BufferPtr CreateBuffer(const BufferDesc& desc) override {
    auto buffer = Maker().MakeBuffer(desc);
    return buffer ? Share(std::move(buffer), graveyard_) : nullptr;
  }

  CommandList* BeginFrame() override {
    FrameSlot& slot = Slot();
    dkFenceWait(&slot.done, -1);
    graveyard_->Release(slot.frame);
    ReadTimestamps(slot);
    slot.frame = ++frame_;
    graveyard_->BeginFrame(frame_);
    slot.transient.Reset();
    slot.uploads.Begin();
    commands_.Begin(slot);
    return &commands_;
  }

  Texture* AcquireSwapchain() override {
    Texture* image = swapchain_->Acquire(surface_.PixelSize(), vsync_.load(std::memory_order_relaxed), &Slot().acquired);
    if (image) {
      commands_.WaitAcquired();
    }
    return image;
  }

  void SubmitFrame() override {
    FrameSlot& slot = Slot();
    const DkCmdList frame = commands_.Finish();
    const DkCmdList uploads = slot.uploads.Finish(*descriptors_, std::exchange(new_code_, false));
    if (!lost()) {
      dkQueueSubmitCommands(queue_, uploads);
      dkQueueSubmitCommands(queue_, frame);
      dkQueueSignalFence(queue_, &slot.done, true);
      if (!swapchain_->Present()) {
        dkQueueFlush(queue_);
      }
    }
    slot_index_ = (slot_index_ + 1) % kFrameSlots;
  }

  uint32_t timestamp_capacity() const override { return slots_[0]->timestamps && slots_[1]->timestamps ? kTimestampCapacity : 0; }
  bool LastTimestamps(std::vector<double>& milliseconds) override {
    milliseconds = last_timestamps_;
    return !milliseconds.empty();
  }

  void SetVsync(bool vsync) override { vsync_.store(vsync, std::memory_order_relaxed); }

  std::optional<ReadImage> ReadTexture(const Texture* texture, uint32_t level, uint32_t layer) override {
    const FormatInfo& format = InfoOf(texture ? texture->desc.format : Format::kUnknown);
    if (!texture || format.block_edge != 1 || format.depth || level >= texture->desc.levels) {
      LogError("deko3d: cannot read back {} (level {}, layer {})", texture ? texture->desc.name : "nothing", level, layer);
      return std::nullopt;
    }
    ReadImage image;
    image.width = std::max(texture->desc.width >> level, 1u);
    image.height = std::max(texture->desc.height >> level, 1u);
    image.format = texture->desc.format;
    image.row_bytes = image.width * format.block_bytes;
    auto pixels = ReadBack(uint64_t(image.row_bytes) * image.height, [&](DkCmdBuf commands, DkGpuAddr to) {
      const DkImageView view = ViewOf(*Of(texture), layer, level);
      const DkImageRect rect = {0, 0, SliceOf(*Of(texture), layer), image.width, image.height, 1};
      const DkCopyBuf destination = {to, image.row_bytes, 0};
      dkCmdBufCopyImageToBuffer(commands, &view, &rect, &destination, 0);
    });
    if (!pixels) {
      return std::nullopt;
    }
    image.pixels = std::move(*pixels);
    return image;
  }

  std::optional<std::vector<uint8_t>> ReadBuffer(const Buffer* buffer, uint64_t offset, uint64_t size) override {
    if (!buffer || size == 0 || offset + size > buffer->desc.size) {
      LogError("deko3d: cannot read back {} bytes of {}", size, buffer ? buffer->desc.name : "nothing");
      return std::nullopt;
    }
    return ReadBack(size, [&](DkCmdBuf commands, DkGpuAddr to) { dkCmdBufCopyBuffer(commands, Of(buffer)->memory.gpu + offset, to, uint32_t(size)); });
  }

  void WaitIdle() override { dkQueueWaitIdle(queue_); }
  bool lost() const override { return dkQueueIsInErrorState(queue_); }

 protected:
  Sampler* MakeSampler(const SamplerDesc& desc) override {
    const DkSampler state = ToDk(desc);
    DkSamplerDescriptor descriptor;
    dkSamplerDescriptorInitialize(&descriptor, &state);
    const std::optional<uint32_t> slot = descriptors_->AddSampler(descriptor);
    if (!slot) {
      return nullptr;
    }
    auto* sampler = new DekoSampler;
    sampler->descriptor = *slot;
    return sampler;
  }

  Shader* MakeShader(Stage stage, std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) override {
    auto shader = std::make_unique<DekoShader>();
    if (!LoadShader(pools_->code, entry, code, &shader->handle, &shader->code)) {
      return nullptr;
    }
    new_code_ = true;
    shader->stage = stage;
    shader->resources = resources;
    return shader.release();
  }

  ComputePipeline* MakeComputePipeline(std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) override {
    auto pipeline = std::make_unique<DekoComputePipeline>();
    if (!LoadShader(pools_->code, entry, code, &pipeline->handle, &pipeline->code)) {
      return nullptr;
    }
    new_code_ = true;
    pipeline->resources = resources;
    return pipeline.release();
  }

  GraphicsPipeline* MakePipeline(const GraphicsPipelineDesc& desc) override {
    if (!desc.vertex) {
      LogError("deko3d: a pipeline has no vertex shader");
      return nullptr;
    }
    auto* pipeline = new DekoPipeline;
    pipeline->vertex = Of(desc.vertex);
    pipeline->fragment = Of(desc.fragment);
    pipeline->primitive = ToDk(desc.primitive);
    pipeline->attribute_count = desc.attribute_count;
    for (uint32_t i = 0; i < desc.attribute_count; ++i) {
      pipeline->attributes[i] = ToDk(desc.attributes[i]);
    }
    pipeline->buffer_count = desc.buffer_count;
    for (uint32_t i = 0; i < desc.buffer_count; ++i) {
      pipeline->buffers[i] = ToDk(desc.buffers[i]);
    }
    pipeline->rasterizer = ToDk(desc.raster);
    pipeline->depth_bias = desc.raster.depth_bias;
    pipeline->slope_bias = desc.raster.slope_bias;
    dkColorStateDefaults(&pipeline->colour);
    dkColorWriteStateDefaults(&pipeline->colour_write);
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      const BlendTarget& blend = desc.blend[i];
      dkColorStateSetBlendEnable(&pipeline->colour, i, blend.enable);
      dkColorWriteStateSetMask(&pipeline->colour_write, i, blend.write_mask);
      pipeline->blend[i] = ToDk(blend);
      pipeline->blend_count = blend.enable ? i + 1 : pipeline->blend_count;
    }
    pipeline->blend_alpha = AlphaBlendCommands({pipeline->blend.data(), pipeline->blend_count});
    pipeline->depth_stencil = ToDk(desc.depth_stencil);
    pipeline->stencil_read_mask = desc.depth_stencil.read_mask;
    pipeline->stencil_write_mask = desc.depth_stencil.write_mask;
    return pipeline;
  }

  // The caches go with the device, once the GPU is idle.
  void DestroySampler(Sampler* sampler) override { delete static_cast<DekoSampler*>(sampler); }
  void DestroyShader(Shader* shader) override {
    pools_->code.Free(Of(shader)->code);
    delete static_cast<DekoShader*>(shader);
  }
  void DestroyPipeline(GraphicsPipeline* pipeline) override { delete static_cast<DekoPipeline*>(pipeline); }
  void DestroyComputePipeline(ComputePipeline* pipeline) override {
    pools_->code.Free(Of(pipeline)->code);
    delete static_cast<DekoComputePipeline*>(pipeline);
  }

 private:
  FrameSlot& Slot() { return *slots_[slot_index_]; }
  ResourceMaker Maker() const { return {device_, *pools_, *descriptors_}; }

  // Commands of their own, run at once and waited for.
  template <typename Record>
  void RunNow(Record&& record) {
    immediate_->Begin();
    record(immediate_->commands());
    dkQueueSubmitCommands(queue_, immediate_->Finish());
    dkQueueWaitIdle(queue_);
  }

  // `size` bytes the copy `record` records writes for the CPU, waiting for the GPU.
  template <typename Record>
  std::optional<std::vector<uint8_t>> ReadBack(uint64_t size, Record&& record) {
    const Memory memory = lost() ? Memory{} : pools_->readback.Allocate(size, kReadAlignment);
    if (!memory) {
      return std::nullopt;
    }
    RunNow([&](DkCmdBuf commands) {
      dkCmdBufBarrier(commands, DkBarrier_Full, 0);
      record(commands, memory.gpu);
      dkCmdBufBarrier(commands, DkBarrier_Full, 0);
    });
    std::vector<uint8_t> bytes(memory.cpu, memory.cpu + size);
    pools_->readback.Free(memory);
    return bytes;
  }

  // What stands in for a texture or buffer a slot is not given: a black texel and a buffer of zeros. They take the first
  // place in the descriptor sets, which is where the GPU looks for a texture never bound.
  bool MakeEmptyBindings() {
    empty_texture_ = Maker().MakeTexture({TextureType::k2D, Format::kRGBA8, 1, 1, 1, 1, kUsageSampled | kUsageColourTarget, "empty"});
    empty_buffer_ = Maker().MakeBuffer({kEmptyBufferBytes, kUsageStorage, "empty"});
    const auto* sampler = Of(GetSampler({}));
    if (!empty_texture_ || !empty_buffer_ || !sampler) {
      return false;
    }
    commands_.SetEmpty({dkMakeTextureHandle(*empty_texture_->descriptor, sampler->descriptor), {empty_buffer_->memory.gpu, kEmptyBufferBytes}});
    return true;
  }

  // What the queue keeps for its whole life: the descriptor sets, the state no pipeline sets, the empty bindings filled.
  void SetUp(DkCmdBuf commands) {
    descriptors_->Bind(commands);
    descriptors_->Write(commands);

    DkMultisampleState multisample;
    dkMultisampleStateDefaults(&multisample);
    dkCmdBufBindMultisampleState(commands, &multisample);
    dkCmdBufSetPrimitiveRestart(commands, false, 0);
    dkCmdBufSetLineWidth(commands, 1.0f);

    const DkImageView view = ViewOf(*empty_texture_, 0, 0);
    const DkImageView* views[] = {&view};
    const DkScissor scissor = {0, 0, 1, 1};
    constexpr std::array<float, 4> kBlack{};
    dkCmdBufBindRenderTargets(commands, views, 1, nullptr);
    dkCmdBufSetScissors(commands, 0, &scissor, 1);
    dkCmdBufClearColor(commands, 0, DkColorMask_RGBA, kBlack.data());
    constexpr std::array<uint8_t, kEmptyBufferBytes> kZeros{};
    dkCmdBufPushData(commands, empty_buffer_->memory.gpu, kZeros.data(), kEmptyBufferBytes);
    dkCmdBufBarrier(commands, DkBarrier_Full, kInvalidateAll);
  }

  // The times the slot's last frame wrote, which has finished.
  void ReadTimestamps(FrameSlot& slot) {
    last_timestamps_.clear();
    std::array<uint64_t, kTimestampCapacity> ticks{};
    const uint32_t written = std::exchange(slot.timestamps_written, 0);
    for (uint32_t i = 0; i < written; ++i) {
      std::memcpy(&ticks[i], slot.timestamps.cpu + i * kTimestampBytes + sizeof(uint64_t), sizeof(uint64_t));
      last_timestamps_.push_back(ticks[i] >= ticks[0] ? double(dkTimestampToNs(ticks[i] - ticks[0])) / 1e6 : 0.0);
    }
  }

  const Surface& surface_;
  DkDevice device_ = nullptr;
  DkQueue queue_ = nullptr;
  std::unique_ptr<MemoryPools> pools_;
  std::unique_ptr<DescriptorSets> descriptors_;
  std::shared_ptr<Graveyard> graveyard_;
  std::unique_ptr<CommandRecorder> immediate_;
  std::array<std::unique_ptr<FrameSlot>, kFrameSlots> slots_;
  uint32_t slot_index_ = 0;
  uint64_t frame_ = 0;  // the frame being recorded, counted from 1
  DekoCommandList commands_;
  std::unique_ptr<Swapchain> swapchain_;
  std::unique_ptr<DekoTexture> empty_texture_;  // these two go with their pools
  std::unique_ptr<DekoBuffer> empty_buffer_;
  bool new_code_ = false;  // shaders loaded since the last submit
  std::atomic<bool> vsync_{true};
  std::vector<double> last_timestamps_;
};

std::unique_ptr<Device> CreateDevice(const Surface& surface, const DeviceOptions& options, Driver driver, std::string* why) {
  auto device = std::make_unique<DekoDevice>(surface, options, driver);
  if (!device->Create(options, why)) {
    return nullptr;
  }
  return device;
}

constexpr Driver kDrivers[] = {Driver::kDeko3D};

}  // namespace

const BackendEntry& Backend() {
  static const BackendEntry entry{"deko3d", kDrivers, false, CreateDevice};
  return entry;
}

}  // namespace detip::native::render::rhi::deko3d

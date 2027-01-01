// The SDL GPU backend of the render hardware interface (rhi.h, docs/native_rhi.md): SDL3's GPU API, which runs on
// Direct3D 12 or Vulkan on Windows, Vulkan on Linux and Android, and Metal on macOS and iOS.
//
// A frame is two SDL command buffers. The frame's commands are recorded into the second as the renderer asks for them.
// Everything the CPU hands the GPU during the frame (uploads of textures and buffers, the transient vertices) is
// written into transfer buffers at once and copied by the first, recorded and submitted just before the second, so it
// reaches the GPU ahead of every command of the frame wherever in the frame it was asked for. Each frame slot keeps its
// transfer buffers and transient GPU buffers, reused once its fence says the GPU is done with the frame before.

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "render/render_log.h"
#include "render/rhi/block_transcode.h"
#include "render/rhi/rhi_backend.h"
#include "render/rhi/sdlgpu/sdlgpu_convert.h"

namespace detip::native::render::rhi::sdlgpu {

namespace {

constexpr uint32_t kFrameSlots = 2;
// The swapchain's images, SDL's frames in flight. With two, v-sync shows a frame that took longer than one refresh a
// refresh later and holds the next frame's image until then, so a 120 Hz screen drops straight to 60 frames a second. With
// three the GPU draws the next frame while one waits to be shown, and the frame rate falls only as far as the GPU's.
constexpr uint32_t kSwapchainImages = 3;
// GPU timestamps a frame may write (Device::timestamp_capacity).
constexpr uint32_t kTimestampCapacity = 32;
constexpr uint32_t kTransientBlockBytes = 8u << 20;
constexpr uint32_t kStagingBlockBytes = 16u << 20;
constexpr uint32_t kStagingKeptBytes = 64u << 20;  // staging a slot keeps between frames; more is let go
constexpr uint32_t kUploadAlignment = 512;          // Direct3D 12's placement alignment, so SDL copies nothing again
constexpr uint32_t kMostSdlMessages = 200;          // SDL's log messages logged while validation is on

uint64_t AlignUp(uint64_t value, uint64_t alignment) {
  return (value + alignment - 1) / alignment * alignment;
}

struct SdlSampler final : Sampler {
  SDL_GPUSampler* handle = nullptr;
};

struct SdlShader final : Shader {
  SDL_GPUShader* handle = nullptr;
};

struct SdlPipeline final : GraphicsPipeline {
  SDL_GPUGraphicsPipeline* handle = nullptr;
};

struct SdlComputePipeline final : ComputePipeline {
  SDL_GPUComputePipeline* handle = nullptr;
};

struct SdlTexture final : Texture {
  SDL_GPUTexture* handle = nullptr;
  bool transcoded = false;  // kept in TranscodedFormat(desc.format), its uploads turned into that
};

struct SdlBuffer final : Buffer {
  SDL_GPUBuffer* handle = nullptr;
};

struct SdlAcceleration final : AccelerationStructure {
  SDL_GPUAccelerationStructure* handle = nullptr;
};

SDL_GPUTexture* HandleOf(const Texture* texture) {
  return texture ? static_cast<const SdlTexture*>(texture)->handle : nullptr;
}

SDL_GPUBuffer* HandleOf(const Buffer* buffer) {
  return buffer ? static_cast<const SdlBuffer*>(buffer)->handle : nullptr;
}

SDL_GPUSampler* HandleOf(const Sampler* sampler) {
  return sampler ? static_cast<const SdlSampler*>(sampler)->handle : nullptr;
}

SDL_GPUShader* HandleOf(const Shader* shader) {
  return shader ? static_cast<const SdlShader*>(shader)->handle : nullptr;
}

SDL_GPUGraphicsPipeline* HandleOf(const GraphicsPipeline* pipeline) {
  return pipeline ? static_cast<const SdlPipeline*>(pipeline)->handle : nullptr;
}

SDL_GPUComputePipeline* HandleOf(const ComputePipeline* pipeline) {
  return pipeline ? static_cast<const SdlComputePipeline*>(pipeline)->handle : nullptr;
}

SDL_GPUAccelerationStructure* HandleOf(const AccelerationStructure* structure) {
  return structure ? static_cast<const SdlAcceleration*>(structure)->handle : nullptr;
}

// SDL properties naming an object for debuggers, or 0 when it has no name. Destroyed by the caller.
SDL_PropertiesID NameProperties(const char* key, const std::string& name) {
  if (name.empty()) {
    return 0;
  }
  const SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetStringProperty(props, key, name.c_str());
  return props;
}

// A transfer buffer the CPU writes during a frame: mapped while the frame records, unmapped before it is submitted.
struct TransferBlock {
  SDL_GPUTransferBuffer* transfer = nullptr;
  uint8_t* host = nullptr;
  uint32_t capacity = 0;
  uint32_t used = 0;
  uint32_t sent = 0;  // of `used`, what a part of the frame already submitted took along (transient memory only)
};

// Transient memory: a transfer block and a GPU buffer of the same size, copied from `sent` up to `used` at each submit.
struct TransientBlock {
  TransferBlock staging;
  std::shared_ptr<SdlBuffer> gpu;
};

struct TextureUpload {
  SDL_GPUTransferBuffer* transfer = nullptr;
  uint32_t offset = 0;
  uint32_t pixels_per_row = 0;
  uint32_t rows = 0;
  SDL_GPUTextureRegion region{};
  std::shared_ptr<Texture> keep;  // alive until the upload is recorded
};

struct BufferUpload {
  SDL_GPUTransferBuffer* transfer = nullptr;
  uint32_t offset = 0;
  SDL_GPUBufferRegion region{};
  std::shared_ptr<Buffer> keep;
};

struct FrameSlot {
  SDL_GPUFence* fence = nullptr;
  SDL_GPUTimestampQueries* timestamps = nullptr;  // null where SDL GPU has none (the DeTiP local change to SDL)
  uint32_t timestamps_written = 0;
  std::vector<TransientBlock> transient;
  size_t transient_current = 0;
  std::vector<TransferBlock> staging;
  size_t staging_current = 0;
  std::vector<TextureUpload> texture_uploads;
  std::vector<BufferUpload> buffer_uploads;
};

class SdlDevice;

// What a render pass has bound, so a draw that binds the same again costs nothing: SDL GPU tracks every resource a
// bind names in a list it searches at each bind, and a pipeline bound again makes it copy every descriptor again.
struct BoundState {
  const GraphicsPipeline* pipeline = nullptr;
  std::array<std::array<TextureBinding, kMaxTextureSlots>, 2> textures{};
  std::array<uint32_t, 2> texture_count{};
  std::array<std::array<const Buffer*, kMaxStorageSlots>, 2> storage{};
  std::array<uint32_t, 2> storage_count{};
  std::array<BufferBinding, kMaxVertexBuffers> vertices{};
  uint32_t vertex_count = 0;
  BufferBinding indices;
  IndexFormat index_format = IndexFormat::k16;
  bool has_indices = false;
};

// Whether `bound` already holds `wanted` from `first` on.
template <typename T, size_t N>
bool Holds(const std::array<T, N>& bound, uint32_t bound_count, uint32_t first, std::span<const T> wanted, bool (*same)(const T&, const T&)) {
  if (first + wanted.size() > bound_count) {
    return false;
  }
  for (size_t i = 0; i < wanted.size(); ++i) {
    if (!same(bound[first + i], wanted[i])) {
      return false;
    }
  }
  return true;
}

bool SameTexture(const TextureBinding& a, const TextureBinding& b) { return a.texture == b.texture && a.sampler == b.sampler; }
bool SameBuffer(const Buffer* const& a, const Buffer* const& b) { return a == b; }
bool SameBinding(const BufferBinding& a, const BufferBinding& b) { return a.buffer == b.buffer && a.offset == b.offset; }

class SdlCommandList final : public CommandList {
 public:
  explicit SdlCommandList(SdlDevice& device) : device_(device) {}

  void Begin(SDL_GPUCommandBuffer* commands) {
    commands_ = commands;
    pass_ = nullptr;
    held_ = nullptr;
    copy_ = nullptr;
    compute_ = nullptr;
    builds_ = nullptr;
  }
  // Ends whatever pass is open.
  void EndPasses() {
    EndRenderPass();
    EndHeldPass();
    EndComputePass();
    EndBuildPass();
    if (copy_) {
      SDL_EndGPUCopyPass(copy_);
      copy_ = nullptr;
    }
  }

  // Ends whatever pass is open; the command buffer then goes to its submit.
  SDL_GPUCommandBuffer* Finish() {
    EndPasses();
    SDL_GPUCommandBuffer* commands = commands_;
    commands_ = nullptr;
    return commands;
  }
  SDL_GPUCommandBuffer* commands() const { return commands_; }

  void BeginRenderPass(const RenderPassDesc& desc) override {
    EndRenderPass();
    ++serial_;
    if (Continues(desc)) {
      pass_ = std::exchange(held_, nullptr);
      ResetDynamicState(desc);
      return;
    }
    EndPasses();
    SDL_GPUColorTargetInfo colours[kMaxColourTargets] = {};
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      const ColourAttachment& a = desc.colours[i];
      colours[i].texture = HandleOf(a.texture);
      colours[i].mip_level = a.level;
      colours[i].layer_or_depth_plane = a.layer;
      colours[i].clear_color = {a.clear[0], a.clear[1], a.clear[2], a.clear[3]};
      colours[i].load_op = ToSdl(a.load);
      colours[i].store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPUDepthStencilTargetInfo depth = {};
    const bool has_depth = desc.depth.texture != nullptr;
    if (has_depth) {
      depth.texture = HandleOf(desc.depth.texture);
      depth.clear_depth = desc.depth.clear_depth;
      depth.load_op = ToSdl(desc.depth.load);
      depth.store_op = SDL_GPU_STOREOP_STORE;
      const bool stencil = InfoOf(desc.depth.texture->desc.format).stencil;
      depth.stencil_load_op = stencil ? ToSdl(desc.depth.stencil_load) : SDL_GPU_LOADOP_DONT_CARE;
      depth.stencil_store_op = stencil ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE;
      depth.clear_stencil = desc.depth.clear_stencil;
    }
    pass_ = SDL_BeginGPURenderPass(commands_, colours, desc.colour_count, has_depth ? &depth : nullptr);
    bound_ = {};
    pass_desc_ = desc;
    if (!pass_) {
      LogError("sdlgpu: a render pass could not begin: {}", SDL_GetError());
    }
  }

  // The pass is only held: the next one may carry on in it (Continues). Whatever needs it over ends it (EndHeldPass).
  void EndRenderPass() override {
    if (pass_) {
      held_ = std::exchange(pass_, nullptr);
    }
  }

  bool in_render_pass() const override { return pass_ != nullptr; }
  uint64_t render_pass_serial() const override { return serial_; }

  void SetPipeline(const GraphicsPipeline* pipeline) override {
    if (pass_ && pipeline && pipeline != bound_.pipeline) {
      SDL_BindGPUGraphicsPipeline(pass_, HandleOf(pipeline));
      bound_.pipeline = pipeline;
    }
  }

  void SetViewport(const Viewport& viewport) override {
    if (pass_) {
      const SDL_GPUViewport v = {viewport.x, viewport.y, viewport.width, viewport.height, viewport.min_depth, viewport.max_depth};
      SDL_SetGPUViewport(pass_, &v);
    }
  }

  void SetScissor(const Rect& rect) override {
    if (pass_) {
      const SDL_Rect r = {rect.x, rect.y, rect.width, rect.height};
      SDL_SetGPUScissor(pass_, &r);
    }
  }

  void SetStencilReference(uint8_t reference) override {
    if (pass_) {
      SDL_SetGPUStencilReference(pass_, reference);
    }
  }

  void SetBlendConstants(const std::array<float, 4>& constants) override {
    if (pass_) {
      SDL_SetGPUBlendConstants(pass_, SDL_FColor{constants[0], constants[1], constants[2], constants[3]});
    }
  }

  void SetVertexBuffers(uint32_t first, std::span<const BufferBinding> buffers) override {
    if (!pass_ || buffers.empty() || Holds(bound_.vertices, bound_.vertex_count, first, buffers, SameBinding)) {
      return;
    }
    Remember(bound_.vertices, bound_.vertex_count, first, buffers);
    SDL_GPUBufferBinding bindings[kMaxVertexBuffers] = {};
    const uint32_t count = uint32_t(std::min<size_t>(buffers.size(), kMaxVertexBuffers));
    for (uint32_t i = 0; i < count; ++i) {
      bindings[i] = {HandleOf(buffers[i].buffer), uint32_t(buffers[i].offset)};
    }
    SDL_BindGPUVertexBuffers(pass_, first, bindings, count);
  }

  void SetIndexBuffer(const BufferBinding& buffer, IndexFormat format) override {
    if (pass_ && !(bound_.has_indices && SameBinding(bound_.indices, buffer) && bound_.index_format == format)) {
      bound_.indices = buffer;
      bound_.index_format = format;
      bound_.has_indices = true;
      const SDL_GPUBufferBinding binding = {HandleOf(buffer.buffer), uint32_t(buffer.offset)};
      SDL_BindGPUIndexBuffer(pass_, &binding, format == IndexFormat::k16 ? SDL_GPU_INDEXELEMENTSIZE_16BIT : SDL_GPU_INDEXELEMENTSIZE_32BIT);
    }
  }

  void SetTextures(Stage stage, uint32_t first_slot, std::span<const TextureBinding> textures) override {
    if (stage == Stage::kCompute) {
      SetComputeTextures(first_slot, textures);
      return;
    }
    const size_t s = size_t(stage);
    if (!pass_ || textures.empty() || Holds(bound_.textures[s], bound_.texture_count[s], first_slot, textures, SameTexture)) {
      return;
    }
    Remember(bound_.textures[s], bound_.texture_count[s], first_slot, textures);
    SDL_GPUTextureSamplerBinding bindings[kMaxTextureSlots] = {};
    const uint32_t count = uint32_t(std::min<size_t>(textures.size(), kMaxTextureSlots));
    for (uint32_t i = 0; i < count; ++i) {
      bindings[i].texture = HandleOf(textures[i].texture);
      bindings[i].sampler = HandleOf(textures[i].sampler);
    }
    if (stage == Stage::kVertex) {
      CheckVertexTextures(textures);
      SDL_BindGPUVertexSamplers(pass_, first_slot, bindings, count);
    } else {
      SDL_BindGPUFragmentSamplers(pass_, first_slot, bindings, count);
    }
  }

  void SetStorageBuffers(Stage stage, uint32_t first_slot, std::span<const Buffer* const> buffers) override {
    if (stage == Stage::kCompute) {
      SetComputeStorageBuffers(first_slot, buffers);
      return;
    }
    const size_t s = size_t(stage);
    if (!pass_ || buffers.empty() || Holds(bound_.storage[s], bound_.storage_count[s], first_slot, buffers, SameBuffer)) {
      return;
    }
    Remember(bound_.storage[s], bound_.storage_count[s], first_slot, buffers);
    SDL_GPUBuffer* handles[kMaxStorageSlots] = {};
    const uint32_t count = uint32_t(std::min<size_t>(buffers.size(), kMaxStorageSlots));
    for (uint32_t i = 0; i < count; ++i) {
      handles[i] = HandleOf(buffers[i]);
    }
    if (stage == Stage::kVertex) {
      SDL_BindGPUVertexStorageBuffers(pass_, first_slot, handles, count);
    } else {
      SDL_BindGPUFragmentStorageBuffers(pass_, first_slot, handles, count);
    }
  }

  void PushUniforms(Stage stage, uint32_t slot, const void* data, uint32_t bytes) override {
    switch (stage) {
      case Stage::kVertex: SDL_PushGPUVertexUniformData(commands_, slot, data, bytes); break;
      case Stage::kFragment: SDL_PushGPUFragmentUniformData(commands_, slot, data, bytes); break;
      case Stage::kCompute: SDL_PushGPUComputeUniformData(commands_, slot, data, bytes); break;
    }
  }

  void Draw(uint32_t vertex_count, uint32_t first_vertex, uint32_t instance_count) override {
    if (pass_ && vertex_count && instance_count) {
      SDL_DrawGPUPrimitives(pass_, vertex_count, instance_count, first_vertex, 0);
      Count(vertex_count, instance_count);
    }
  }

  void DrawIndexed(uint32_t index_count, uint32_t first_index, int32_t vertex_offset, uint32_t instance_count) override {
    if (pass_ && index_count && instance_count) {
      SDL_DrawGPUIndexedPrimitives(pass_, index_count, instance_count, first_index, vertex_offset, 0);
      Count(index_count, instance_count);
    }
  }

  void DrawIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) override {
    if (pass_ && arguments && count) {
      SDL_DrawGPUPrimitivesIndirect(pass_, HandleOf(arguments), uint32_t(offset), count);
      Count(0, 0);
    }
  }

  void DrawIndexedIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) override {
    if (pass_ && arguments && count) {
      SDL_DrawGPUIndexedPrimitivesIndirect(pass_, HandleOf(arguments), uint32_t(offset), count);
      Count(0, 0);
    }
  }

  void CopyTexture(const TextureRegion& to, const TextureRegion& from) override {
    if (!to.texture || !from.texture) {
      return;
    }
    if (!copy_) {
      EndPasses();
      copy_ = SDL_BeginGPUCopyPass(commands_);
    }
    const uint32_t width = from.width ? from.width : std::max(from.texture->desc.width >> from.level, 1u);
    const uint32_t height = from.height ? from.height : std::max(from.texture->desc.height >> from.level, 1u);
    const SDL_GPUTextureLocation source = {HandleOf(from.texture), from.level, from.layer, from.x, from.y, 0};
    const SDL_GPUTextureLocation destination = {HandleOf(to.texture), to.level, to.layer, to.x, to.y, 0};
    SDL_CopyGPUTextureToTexture(copy_, &source, &destination, width, height, 1, false);
  }

  void BlitTexture(const TextureRegion& to, const TextureRegion& from) override {
    if (!to.texture || !from.texture) {
      return;
    }
    EndPasses();
    SDL_GPUBlitInfo info = {};
    info.source.texture = HandleOf(from.texture);
    info.source.mip_level = from.level;
    info.source.layer_or_depth_plane = from.layer;
    info.source.x = from.x;
    info.source.y = from.y;
    info.source.w = from.width ? from.width : std::max(from.texture->desc.width >> from.level, 1u);
    info.source.h = from.height ? from.height : std::max(from.texture->desc.height >> from.level, 1u);
    info.destination.texture = HandleOf(to.texture);
    info.destination.mip_level = to.level;
    info.destination.layer_or_depth_plane = to.layer;
    info.destination.x = to.x;
    info.destination.y = to.y;
    info.destination.w = to.width ? to.width : std::max(to.texture->desc.width >> to.level, 1u);
    info.destination.h = to.height ? to.height : std::max(to.texture->desc.height >> to.level, 1u);
    info.load_op = SDL_GPU_LOADOP_DONT_CARE;
    info.filter = SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(commands_, &info);
  }

  // A compute pass: the buffers its dispatches write bound read write from slot 0. SDL GPU keeps the contents of a
  // written buffer (no cycling): a dispatch may write only part of it.
  void BeginComputePass(std::span<const Buffer* const> written) override {
    EndPasses();
    SDL_GPUStorageBufferReadWriteBinding bindings[kMaxStorageSlots] = {};
    const uint32_t count = uint32_t(std::min<size_t>(written.size(), kMaxStorageSlots));
    for (uint32_t i = 0; i < count; ++i) {
      bindings[i].buffer = HandleOf(written[i]);
      bindings[i].cycle = false;
    }
    compute_ = SDL_BeginGPUComputePass(commands_, nullptr, 0, bindings, count);
    if (!compute_) {
      LogError("sdlgpu: a compute pass could not begin: {}", SDL_GetError());
    }
  }

  void EndComputePass() override {
    if (compute_) {
      SDL_EndGPUComputePass(compute_);
      compute_ = nullptr;
    }
  }

  void SetComputePipeline(const ComputePipeline* pipeline) override {
    if (compute_ && pipeline) {
      SDL_BindGPUComputePipeline(compute_, HandleOf(pipeline));
    }
  }

  void Dispatch(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) override {
    if (compute_ && groups_x && groups_y && groups_z) {
      SDL_DispatchGPUCompute(compute_, groups_x, groups_y, groups_z);
    }
  }

  // Ray queries (the DeTiP local change to SDL GPU, docs/native_sdl_raytracing.md): builds in an acceleration structure
  // pass of their own, kept open across builds that follow one another.
  void BuildBottomLevel(AccelerationStructure* structure, std::span<const RayGeometry> geometries, bool update) override {
    if (!structure || geometries.empty() || !BeginBuildPass()) {
      return;
    }
    std::vector<SDL_GPUAccelerationStructureTriangles> triangles(geometries.size());
    for (size_t i = 0; i < geometries.size(); ++i) {
      const RayGeometry& g = geometries[i];
      SDL_GPUAccelerationStructureTriangles& t = triangles[i];
      t.vertex_buffer = HandleOf(g.vertices);
      t.vertex_offset = g.vertex_offset;
      t.vertex_stride = g.vertex_stride;
      t.vertex_count = g.vertex_count;
      t.vertex_format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
      t.index_buffer = HandleOf(g.indices);
      t.index_offset = g.index_offset;
      t.index_size = g.index_format == IndexFormat::k16 ? SDL_GPU_INDEXELEMENTSIZE_16BIT : SDL_GPU_INDEXELEMENTSIZE_32BIT;
      t.index_count = g.indices ? g.index_count : 0;
      t.flags = g.opaque ? SDL_GPU_GEOMETRYFLAG_OPAQUE : 0;
    }
    SDL_BuildGPUBottomLevelAccelerationStructure(builds_, HandleOf(structure), triangles.data(), uint32_t(triangles.size()), update && structure->desc.updatable);
  }

  void BuildTopLevel(AccelerationStructure* structure, std::span<const RayInstance> instances) override {
    if (!structure || !BeginBuildPass()) {
      return;
    }
    std::vector<SDL_GPUAccelerationStructureInstance> converted(instances.size());
    for (size_t i = 0; i < instances.size(); ++i) {
      const RayInstance& from = instances[i];
      SDL_GPUAccelerationStructureInstance& to = converted[i];
      std::memcpy(to.transform, from.transform, sizeof(to.transform));
      to.instance_id = from.id & 0xFFFFFFu;
      to.mask = from.mask;
      to.flags = SDL_GPU_INSTANCEFLAG_TRIANGLE_CULL_DISABLE;
      to.bottom_level = HandleOf(from.bottom);
    }
    SDL_BuildGPUTopLevelAccelerationStructure(builds_, HandleOf(structure), converted.data(), uint32_t(converted.size()), false);
  }

  void Compact(const AccelerationStructure* source, AccelerationStructure* destination) override {
    if (source && destination && BeginBuildPass()) {
      SDL_CompactGPUAccelerationStructure(builds_, HandleOf(source), HandleOf(destination));
    }
  }

  void SetComputeAccelerationStructures(uint32_t first_slot, std::span<const AccelerationStructure* const> structures) override {
    if (!compute_ || structures.empty()) {
      return;
    }
    SDL_GPUAccelerationStructure* handles[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE] = {};
    const uint32_t count = uint32_t(std::min<size_t>(structures.size(), SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE));
    for (uint32_t i = 0; i < count; ++i) {
      handles[i] = HandleOf(structures[i]);
    }
    SDL_BindGPUComputeAccelerationStructures(compute_, first_slot, handles, count);
  }

  void SetFragmentAccelerationStructures(uint32_t first_slot, std::span<const AccelerationStructure* const> structures) override {
    if (!pass_ || structures.empty()) {
      return;
    }
    SDL_GPUAccelerationStructure* handles[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE] = {};
    const uint32_t count = uint32_t(std::min<size_t>(structures.size(), SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE));
    for (uint32_t i = 0; i < count; ++i) {
      handles[i] = HandleOf(structures[i]);
    }
    SDL_BindGPUFragmentAccelerationStructures(pass_, first_slot, handles, count);
  }

  void UploadTexture(const TextureRegion& to, std::span<const uint8_t> data) override;
  void UploadBuffer(Buffer* to, uint64_t offset, std::span<const uint8_t> data) override;
  TransientSpan Allocate(uint64_t size, uint64_t alignment) override;
  void WriteTimestamp(uint32_t index) override;

 private:
  void CheckVertexTextures(std::span<const TextureBinding> textures);
  // One draw more, its triangles as a list's (a strip's few are counted short).
  void Count(uint32_t vertices, uint32_t instances) {
    ++draw_counts_.draws;
    draw_counts_.triangles += uint64_t(vertices / 3) * instances;
  }

  // Whether a pass on `desc` can carry on in the held one: the same targets, all of them loaded, and nothing recorded
  // between the two (that would have ended the held pass).
  bool Continues(const RenderPassDesc& desc) const {
    if (held_ == nullptr || desc.colour_count != pass_desc_.colour_count || desc.depth.texture != pass_desc_.depth.texture) {
      return false;
    }
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      const ColourAttachment& wanted = desc.colours[i];
      const ColourAttachment& open = pass_desc_.colours[i];
      if (wanted.load != LoadOp::kLoad || wanted.texture != open.texture || wanted.level != open.level || wanted.layer != open.layer) {
        return false;
      }
    }
    return desc.depth.texture == nullptr || (desc.depth.load == LoadOp::kLoad && desc.depth.stencil_load == LoadOp::kLoad);
  }

  // The dynamic state a new pass starts with (SDL_BeginGPURenderPass): the whole targets, reference 0, blend constants 1.
  void ResetDynamicState(const RenderPassDesc& desc) {
    const Texture* target = desc.colour_count ? desc.colours[0].texture : desc.depth.texture;
    const uint32_t level = desc.colour_count ? desc.colours[0].level : 0;
    const uint32_t width = std::max(target->desc.width >> level, 1u);
    const uint32_t height = std::max(target->desc.height >> level, 1u);
    SetViewport({0.0f, 0.0f, float(width), float(height), 0.0f, 1.0f});
    SetScissor({0, 0, int32_t(width), int32_t(height)});
    SetStencilReference(0);
    SetBlendConstants({1.0f, 1.0f, 1.0f, 1.0f});
  }

  void EndHeldPass() {
    if (held_) {
      SDL_EndGPURenderPass(std::exchange(held_, nullptr));
    }
  }

  // The acceleration structure pass the builds go into, begun outside the other passes; false when it cannot begin.
  bool BeginBuildPass() {
    if (!builds_) {
      EndPasses();
      builds_ = SDL_BeginGPUAccelerationStructurePass(commands_);
      if (!builds_) {
        LogError("sdlgpu: an acceleration structure pass could not begin: {}", SDL_GetError());
      }
    }
    return builds_ != nullptr;
  }

  void EndBuildPass() {
    if (builds_) {
      SDL_EndGPUAccelerationStructurePass(builds_);
      builds_ = nullptr;
    }
  }

  void SetComputeTextures(uint32_t first_slot, std::span<const TextureBinding> textures) {
    if (!compute_ || textures.empty()) {
      return;
    }
    SDL_GPUTextureSamplerBinding bindings[kMaxTextureSlots] = {};
    const uint32_t count = uint32_t(std::min<size_t>(textures.size(), kMaxTextureSlots));
    for (uint32_t i = 0; i < count; ++i) {
      bindings[i].texture = HandleOf(textures[i].texture);
      bindings[i].sampler = HandleOf(textures[i].sampler);
    }
    SDL_BindGPUComputeSamplers(compute_, first_slot, bindings, count);
  }

  void SetComputeStorageBuffers(uint32_t first_slot, std::span<const Buffer* const> buffers) {
    if (!compute_ || buffers.empty()) {
      return;
    }
    SDL_GPUBuffer* handles[kMaxStorageSlots] = {};
    const uint32_t count = uint32_t(std::min<size_t>(buffers.size(), kMaxStorageSlots));
    for (uint32_t i = 0; i < count; ++i) {
      handles[i] = HandleOf(buffers[i]);
    }
    SDL_BindGPUComputeStorageBuffers(compute_, first_slot, handles, count);
  }

  // The bindings from `first` on, as now bound.
  template <typename T, size_t N>
  static void Remember(std::array<T, N>& bound, uint32_t& bound_count, uint32_t first, std::span<const T> wanted) {
    const uint32_t end = uint32_t(std::min<size_t>(first + wanted.size(), N));
    for (uint32_t i = first; i < end; ++i) {
      bound[i] = wanted[i - first];
    }
    // Slots below `first` not bound before are unknown: a later check from 0 must not take them for bound.
    bound_count = first <= bound_count ? std::max(bound_count, end) : 0;
  }

  SdlDevice& device_;
  SDL_GPUCommandBuffer* commands_ = nullptr;
  SDL_GPURenderPass* pass_ = nullptr;
  SDL_GPURenderPass* held_ = nullptr;  // the last render pass, ended by its caller and not yet on the GPU's side
  RenderPassDesc pass_desc_;           // what pass_ or held_ was begun with
  SDL_GPUCopyPass* copy_ = nullptr;
  SDL_GPUComputePass* compute_ = nullptr;
  SDL_GPUAccelerationStructurePass* builds_ = nullptr;
  uint64_t serial_ = 0;
  BoundState bound_;
};

class SdlDevice final : public Device {
 public:
  SdlDevice(const Surface& surface, const DeviceOptions& options, Driver driver) : Device(options.shader_folder, driver), surface_(surface), commands_(*this) {}

  ~SdlDevice() override {
    if (!device_) {
      return;
    }
    SDL_WaitForGPUIdle(device_);
    for (FrameSlot& slot : slots_) {
      ReleaseSlot(slot);
    }
    ReleaseCaches();
    if (window_) {
      SDL_ReleaseWindowFromGPUDevice(device_, window_);
    }
    SDL_DestroyGPUDevice(device_);
  }

  // The device on the driver; false with `why` for the player when it cannot be made.
  bool Create(const DeviceOptions& options, std::string* why) {
    if (options.validation) {
      // SDL GPU's debug mode reports misuse through SDL's assertions, whose handler would stop the program on a dialog:
      // into the log instead, each once. The debug layers' own messages come through SDL's log (its GPU category, from
      // its information up), which goes into the renderer's log too.
      SDL_SetAssertionHandler(LogAssertion, nullptr);
      SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO);
      SDL_SetLogOutputFunction(LogSdlMessage, nullptr);
    }
    window_ = static_cast<SDL_Window*>(surface_.NativeHandle().sdl_window);
    if (!window_) {
      *why = "the surface has no SDL window";
      return false;
    }
    const SDL_PropertiesID props = DeviceProperties(options.validation, options.ray_queries, SdlDriverName(driver()));
    if (!SDL_GPUSupportsProperties(props)) {
      *why = "the graphics card or its driver does not support it";
    } else {
      device_ = SDL_CreateGPUDeviceWithProperties(props);
      if (!device_) {
        *why = std::string("the device could not be made: ") + SDL_GetError();
      }
    }
    SDL_DestroyProperties(props);
    if (!device_) {
      return false;
    }
    driver_ = SDL_GetGPUDeviceDriver(device_);
    const SDL_PropertiesID info = SDL_GetGPUDeviceProperties(device_);
    adapter_ = SDL_GetStringProperty(info, SDL_PROP_GPU_DEVICE_NAME_STRING, "");
    features_.ray_queries = options.ray_queries && SDL_GetBooleanProperty(info, SDL_PROP_GPU_DEVICE_RAY_QUERY_BOOLEAN, false);
    if (options.ray_queries) {
      LogInfo("sdlgpu: ray queries asked for: {}", features_.ray_queries ? "on" : "the GPU or its driver has none in hardware");
    }
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device_);
    if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
      shader_format_ = SDL_GPU_SHADERFORMAT_DXIL;
      shader_extension_ = "dxil";
    } else if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
      shader_format_ = SDL_GPU_SHADERFORMAT_SPIRV;
      shader_extension_ = "spv";
    } else if (formats & SDL_GPU_SHADERFORMAT_MSL) {
      shader_format_ = SDL_GPU_SHADERFORMAT_MSL;
      shader_extension_ = "msl";
    } else {
      *why = std::string("the ") + driver_ + " driver takes none of the shader formats the build makes";
      return false;
    }
    if (!SDL_SetGPUAllowedFramesInFlight(device_, kSwapchainImages)) {
      LogWarn("sdlgpu: {} swapchain images could not be asked for: {}", kSwapchainImages, SDL_GetError());
    }
    if (!SDL_ClaimWindowForGPUDevice(device_, window_)) {
      *why = std::string("the window could not be claimed: ") + SDL_GetError();
      return false;
    }
    vsync_.store(options.vsync, std::memory_order_relaxed);
    ApplyPresentMode();
    swapchain_.desc.format = FromSdl(SDL_GetGPUSwapchainTextureFormat(device_, window_));
    swapchain_.desc.usage = kUsageColourTarget;
    swapchain_.desc.name = "swapchain";
    if (swapchain_.desc.format == Format::kUnknown) {
      *why = "the swapchain's format is not one the renderer knows";
      return false;
    }
    MakeTimestamps();
    return true;
  }

  std::string api_name() const override { return std::string("SDL GPU on ") + DriverTitle(); }
  std::string adapter_name() const override { return adapter_; }
  const char* shader_extension() const override { return shader_extension_; }

  bool Supports(Format format, TextureType type, uint8_t usage) const override {
    return SupportsNatively(format, type, usage) || (Transcodable(usage) && SupportsNatively(TranscodedFormat(format), type, usage));
  }

  TexturePtr CreateTexture(const TextureDesc& desc) override {
    const bool transcoded = TranscodedFormat(desc.format) != desc.format && Transcodable(desc.usage) && !SupportsNatively(desc.format, desc.type, desc.usage);
    SDL_GPUTextureCreateInfo info = {};
    info.type = ToSdl(desc.type);
    info.format = ToSdl(transcoded ? TranscodedFormat(desc.format) : desc.format);
    info.usage = TextureUsageToSdl(desc.usage);
    info.width = desc.width;
    info.height = desc.height;
    info.layer_count_or_depth = desc.type == TextureType::kCube ? 6 : std::max(desc.depth_or_layers, 1u);
    info.num_levels = std::max(desc.levels, 1u);
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.props = NameProperties(SDL_PROP_GPU_TEXTURE_CREATE_NAME_STRING, desc.name);
    if (FragmentOnly(desc)) {
      info.props = info.props ? info.props : SDL_CreateProperties();
      SDL_SetBooleanProperty(info.props, SDL_PROP_GPU_TEXTURE_CREATE_FRAGMENT_SAMPLED_BOOLEAN, true);
    }
    SDL_GPUTexture* handle = SDL_CreateGPUTexture(device_, &info);
    if (info.props) {
      SDL_DestroyProperties(info.props);
    }
    if (!handle) {
      LogError("sdlgpu: a {}x{} {} texture ({}) could not be made: {}", desc.width, desc.height, InfoOf(desc.format).name, desc.name, SDL_GetError());
      return nullptr;
    }
    SDL_GPUDevice* device = device_;
    auto texture = std::shared_ptr<SdlTexture>(new SdlTexture, [device](SdlTexture* t) {
      SDL_ReleaseGPUTexture(device, t->handle);  // SDL keeps it until the frames using it are done
      delete t;
    });
    texture->desc = desc;
    texture->handle = handle;
    texture->transcoded = transcoded;
    return texture;
  }

  BufferPtr CreateBuffer(const BufferDesc& desc) override { return MakeBuffer(desc); }

  AccelerationPtr CreateAccelerationStructure(const AccelerationDesc& desc) override {
    if (!features_.ray_queries) {
      return nullptr;
    }
    SDL_GPUAccelerationStructureCreateInfo info = {};
    info.type = desc.type == AccelerationType::kTop ? SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL : SDL_GPU_ACCELERATIONSTRUCTURETYPE_BOTTOM_LEVEL;
    info.flags = desc.updatable ? SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_UPDATE | SDL_GPU_ACCELERATIONSTRUCTUREFLAG_PREFER_FAST_BUILD : SDL_GPU_ACCELERATIONSTRUCTUREFLAG_PREFER_FAST_TRACE;
    info.flags |= desc.compactable && desc.size == 0 ? SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION : 0;
    info.max_geometries = uint32_t(desc.max_triangles.size());
    info.max_primitive_counts = desc.max_triangles.data();
    info.max_instances = desc.max_instances;
    info.props = SDL_CreateProperties();
    if (!desc.name.empty()) {
      SDL_SetStringProperty(info.props, SDL_PROP_GPU_ACCELERATIONSTRUCTURE_CREATE_NAME_STRING, desc.name.c_str());
    }
    if (desc.size != 0) {
      SDL_SetNumberProperty(info.props, SDL_PROP_GPU_ACCELERATIONSTRUCTURE_CREATE_SIZE_NUMBER, Sint64(desc.size));
    }
    SDL_GPUAccelerationStructure* handle = SDL_CreateGPUAccelerationStructure(device_, &info);
    SDL_DestroyProperties(info.props);
    if (!handle) {
      LogError("sdlgpu: an acceleration structure ({}) could not be made: {}", desc.name, SDL_GetError());
      return nullptr;
    }
    SDL_GPUDevice* device = device_;
    auto structure = std::shared_ptr<SdlAcceleration>(new SdlAcceleration, [device](SdlAcceleration* a) {
      SDL_ReleaseGPUAccelerationStructure(device, a->handle);  // SDL keeps it until the frames using it are done
      delete a;
    });
    structure->desc = desc;
    structure->handle = handle;
    return structure;
  }

  std::optional<uint64_t> CompactedSize(const AccelerationStructure* structure) override {
    Uint64 size = 0;
    if (!features_.ray_queries || !structure || !structure->desc.compactable || structure->desc.size != 0 || !SDL_GetGPUAccelerationStructureCompactedSize(device_, HandleOf(structure), &size)) {
      return std::nullopt;
    }
    return uint64_t(size);
  }

  CommandList* BeginFrame() override {
    FrameSlot& slot = slots_[slot_index_];
    if (slot.fence) {
      SDL_WaitForGPUFences(device_, true, &slot.fence, 1);
      SDL_ReleaseGPUFence(device_, slot.fence);
      slot.fence = nullptr;
    }
    ReadTimestamps(slot);
    if (present_mode_vsync_ != vsync_.load(std::memory_order_relaxed)) {
      ApplyPresentMode();
    }
    TrimStaging(slot);
    for (TransientBlock& block : slot.transient) {
      block.staging.used = block.staging.sent = 0;
    }
    for (TransferBlock& block : slot.staging) {
      block.used = 0;
    }
    MapUploads(slot);
    slot.transient_current = 0;
    slot.staging_current = 0;
    swapchain_acquired_ = false;
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device_);
    if (!commands) {
      LogError("sdlgpu: no command buffer: {}", SDL_GetError());
    }
    commands_.Begin(commands);
    if (commands && slot.timestamps) {
      SDL_ResetGPUTimestampQueries(commands, slot.timestamps, kTimestampCapacity);
    }
    return &commands_;
  }

  // The frame recorded so far goes to the GPU before the wait for an image, which only what is drawn into the image needs:
  // the GPU draws the frame while the display still holds every image, instead of standing still until one comes back.
  Texture* AcquireSwapchain() override {
    if (!commands_.commands()) {
      return nullptr;
    }
    SubmitFramePart();
    if (!commands_.commands()) {
      return nullptr;
    }
    SDL_GPUTexture* texture = nullptr;
    uint32_t width = 0, height = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands_.commands(), window_, &texture, &width, &height) || !texture) {
      return nullptr;  // minimised, or the window is not ready
    }
    swapchain_acquired_ = true;
    swapchain_.handle = texture;
    swapchain_.desc.width = width;
    swapchain_.desc.height = height;
    return &swapchain_;
  }

  void SubmitFrame() override {
    FrameSlot& slot = slots_[slot_index_];
    SDL_GPUCommandBuffer* commands = commands_.Finish();
    UnmapUploads(slot);
    SubmitUploads(slot);
    if (commands && slot.timestamps_written) {
      SDL_ResolveGPUTimestampQueries(commands, slot.timestamps, slot.timestamps_written);
    }
    if (commands) {
      slot.fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
      if (!slot.fence) {
        LogError("sdlgpu: the frame could not be submitted: {}", SDL_GetError());
      }
    }
    swapchain_.handle = nullptr;
    slot_index_ = (slot_index_ + 1) % kFrameSlots;
  }

  void SetVsync(bool vsync) override { vsync_.store(vsync, std::memory_order_relaxed); }

  uint32_t timestamp_capacity() const override { return timestamps_ ? kTimestampCapacity : 0; }
  bool LastTimestamps(std::vector<double>& milliseconds) override {
    milliseconds = last_timestamps_;
    return !milliseconds.empty();
  }

  std::optional<ReadImage> ReadTexture(const Texture* texture, uint32_t level, uint32_t layer) override {
    const FormatInfo& format = texture ? InfoOf(texture->desc.format) : InfoOf(Format::kUnknown);
    if (!texture || format.block_edge != 1 || format.depth || level >= texture->desc.levels) {
      LogError("sdlgpu: cannot read back {} (level {}, layer {})", texture ? texture->desc.name : "nothing", level, layer);
      return std::nullopt;
    }
    ReadImage image;
    image.width = std::max(texture->desc.width >> level, 1u);
    image.height = std::max(texture->desc.height >> level, 1u);
    image.format = texture->desc.format;
    image.row_bytes = image.width * format.block_bytes;
    const uint32_t bytes = image.row_bytes * image.height;

    SDL_GPUTransferBufferCreateInfo info = {SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes, 0};
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(device_, &info);
    SDL_GPUCommandBuffer* commands = transfer ? SDL_AcquireGPUCommandBuffer(device_) : nullptr;
    if (!commands) {
      if (transfer) {
        SDL_ReleaseGPUTransferBuffer(device_, transfer);
      }
      return std::nullopt;
    }
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
    SDL_GPUTextureRegion region = {};
    region.texture = HandleOf(texture);
    region.mip_level = level;
    region.layer = layer;
    region.w = image.width;
    region.h = image.height;
    region.d = 1;
    const SDL_GPUTextureTransferInfo destination = {transfer, 0, image.width, image.height};
    SDL_DownloadFromGPUTexture(copy, &region, &destination);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (fence) {
      SDL_WaitForGPUFences(device_, true, &fence, 1);
      SDL_ReleaseGPUFence(device_, fence);
    }
    const auto* mapped = static_cast<const uint8_t*>(SDL_MapGPUTransferBuffer(device_, transfer, false));
    if (mapped) {
      image.pixels.assign(mapped, mapped + bytes);
      SDL_UnmapGPUTransferBuffer(device_, transfer);
    }
    SDL_ReleaseGPUTransferBuffer(device_, transfer);
    if (!mapped) {
      return std::nullopt;
    }
    return image;
  }

  std::optional<std::vector<uint8_t>> ReadBuffer(const Buffer* buffer, uint64_t offset, uint64_t size) override {
    if (!buffer || size == 0 || offset + size > buffer->desc.size) {
      LogError("sdlgpu: cannot read back {} bytes of {}", size, buffer ? buffer->desc.name : "nothing");
      return std::nullopt;
    }
    SDL_GPUTransferBufferCreateInfo info = {SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, uint32_t(size), 0};
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(device_, &info);
    SDL_GPUCommandBuffer* commands = transfer ? SDL_AcquireGPUCommandBuffer(device_) : nullptr;
    if (!commands) {
      if (transfer) {
        SDL_ReleaseGPUTransferBuffer(device_, transfer);
      }
      return std::nullopt;
    }
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
    const SDL_GPUBufferRegion region = {HandleOf(buffer), uint32_t(offset), uint32_t(size)};
    const SDL_GPUTransferBufferLocation destination = {transfer, 0};
    SDL_DownloadFromGPUBuffer(copy, &region, &destination);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (fence) {
      SDL_WaitForGPUFences(device_, true, &fence, 1);
      SDL_ReleaseGPUFence(device_, fence);
    }
    std::optional<std::vector<uint8_t>> bytes;
    if (const auto* mapped = static_cast<const uint8_t*>(SDL_MapGPUTransferBuffer(device_, transfer, false))) {
      bytes.emplace(mapped, mapped + size);
      SDL_UnmapGPUTransferBuffer(device_, transfer);
    }
    SDL_ReleaseGPUTransferBuffer(device_, transfer);
    return bytes;
  }

  void WaitIdle() override { SDL_WaitForGPUIdle(device_); }
  bool lost() const override { return false; }

  // The command list's uploads and transient memory (sdlgpu_device.cpp, SdlCommandList).
  TransientSpan AllocateTransient(uint64_t size, uint64_t alignment) {
    FrameSlot& slot = slots_[slot_index_];
    for (; slot.transient_current < slot.transient.size(); ++slot.transient_current) {
      TransientBlock& block = slot.transient[slot.transient_current];
      const uint64_t offset = AlignUp(block.staging.used, alignment);
      if (offset + size <= block.staging.capacity) {
        block.staging.used = uint32_t(offset + size);
        return {block.gpu.get(), offset, block.staging.host + offset, size};
      }
    }
    TransientBlock block;
    const uint32_t capacity = uint32_t(std::max<uint64_t>(kTransientBlockBytes, AlignUp(size, 256)));
    block.gpu = MakeBuffer({capacity, kUsageVertex | kUsageIndex, "frame transient"});
    if (!block.gpu || !MakeTransfer(block.staging, capacity)) {
      return {};
    }
    block.staging.used = uint32_t(size);
    slot.transient.push_back(block);
    slot.transient_current = slot.transient.size() - 1;
    return {block.gpu.get(), 0, block.staging.host, size};
  }

  // Room in this frame's staging for `size` bytes: the transfer buffer and the offset.
  bool StageBytes(uint64_t size, SDL_GPUTransferBuffer** transfer, uint32_t* offset, uint8_t** host) {
    FrameSlot& slot = slots_[slot_index_];
    for (; slot.staging_current < slot.staging.size(); ++slot.staging_current) {
      TransferBlock& block = slot.staging[slot.staging_current];
      const uint64_t at = AlignUp(block.used, kUploadAlignment);
      if (at + size <= block.capacity) {
        block.used = uint32_t(at + size);
        *transfer = block.transfer;
        *offset = uint32_t(at);
        *host = block.host + at;
        return true;
      }
    }
    TransferBlock block;
    if (!MakeTransfer(block, uint32_t(std::max<uint64_t>(kStagingBlockBytes, AlignUp(size, kUploadAlignment))))) {
      return false;
    }
    block.used = uint32_t(size);
    *transfer = block.transfer;
    *offset = 0;
    *host = block.host;
    slot.staging.push_back(block);
    slot.staging_current = slot.staging.size() - 1;
    return true;
  }

  FrameSlot& slot() { return slots_[slot_index_]; }

 protected:
  Sampler* MakeSampler(const SamplerDesc& desc) override {
    SDL_GPUSamplerCreateInfo info = {};
    info.min_filter = ToSdl(desc.min);
    info.mag_filter = ToSdl(desc.mag);
    info.mipmap_mode = desc.mip == Filter::kLinear ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.address_mode_u = ToSdl(desc.u);
    info.address_mode_v = ToSdl(desc.v);
    info.address_mode_w = ToSdl(desc.w);
    info.min_lod = 0.0f;
    info.max_lod = 1000.0f;
    SDL_GPUSampler* handle = SDL_CreateGPUSampler(device_, &info);
    if (!handle) {
      LogError("sdlgpu: a sampler could not be made: {}", SDL_GetError());
      return nullptr;
    }
    auto* sampler = new SdlSampler;
    sampler->handle = handle;
    return sampler;
  }

  Shader* MakeShader(Stage stage, std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) override {
    const std::string name(entry);
    SDL_GPUShaderCreateInfo info = {};
    info.code_size = code.size();
    info.code = code.data();
    info.entrypoint = name.c_str();
    info.format = shader_format_;
    info.stage = stage == Stage::kVertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = resources.textures;
    info.num_storage_buffers = resources.storage_buffers;
    info.num_uniform_buffers = resources.uniform_buffers;
    info.props = NameProperties(SDL_PROP_GPU_SHADER_CREATE_NAME_STRING, name);
    if (resources.acceleration_structures != 0) {
      if (!features_.ray_queries) {
        LogError("sdlgpu: shader {} traces rays on a device without ray queries", name);
        if (info.props) {
          SDL_DestroyProperties(info.props);
        }
        return nullptr;
      }
      if (!info.props) {
        info.props = SDL_CreateProperties();
      }
      SDL_SetNumberProperty(info.props, SDL_PROP_GPU_SHADER_CREATE_NUM_ACCELERATION_STRUCTURES_NUMBER, resources.acceleration_structures);
    }
    SDL_GPUShader* handle = SDL_CreateGPUShader(device_, &info);
    if (info.props) {
      SDL_DestroyProperties(info.props);
    }
    if (!handle) {
      LogError("sdlgpu: shader {}: {}", name, SDL_GetError());
      return nullptr;
    }
    auto* shader = new SdlShader;
    shader->stage = stage;
    shader->resources = resources;
    shader->handle = handle;
    return shader;
  }

  // SDL GPU makes pipelines on any thread on each of its drivers: Direct3D 12 and Metal make pipeline states free
  // threaded, and Vulkan's pipeline creation takes SDL's layout lock and makes its render pass for itself
  // (docs/native_rhi.md, pipeline workers).
  bool makes_pipelines_on_any_thread() const override { return true; }

  GraphicsPipeline* MakePipeline(const GraphicsPipelineDesc& desc) override {
    SDL_GPUVertexBufferDescription buffers[kMaxVertexBuffers] = {};
    for (uint32_t i = 0; i < desc.buffer_count; ++i) {
      buffers[i].slot = i;
      buffers[i].pitch = desc.buffers[i].stride;
      buffers[i].input_rate = desc.buffers[i].per_instance ? SDL_GPU_VERTEXINPUTRATE_INSTANCE : SDL_GPU_VERTEXINPUTRATE_VERTEX;
    }
    SDL_GPUVertexAttribute attributes[kMaxVertexAttributes] = {};
    for (uint32_t i = 0; i < desc.attribute_count; ++i) {
      attributes[i].location = i;
      attributes[i].buffer_slot = desc.attributes[i].buffer;
      attributes[i].format = ToSdl(desc.attributes[i].format);
      attributes[i].offset = desc.attributes[i].offset;
    }
    SDL_GPUColorTargetDescription colours[kMaxColourTargets] = {};
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      colours[i].format = ToSdl(desc.colour_formats[i]);
      colours[i].blend_state = ToSdl(desc.blend[i]);
    }

    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = HandleOf(desc.vertex);
    info.fragment_shader = HandleOf(desc.fragment);
    info.vertex_input_state = {buffers, desc.buffer_count, attributes, desc.attribute_count};
    info.primitive_type = ToSdl(desc.primitive);
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = ToSdl(desc.raster.cull);
    info.rasterizer_state.front_face = ToSdl(desc.raster.front);
    info.rasterizer_state.enable_depth_bias = desc.raster.depth_bias != 0.0f || desc.raster.slope_bias != 0.0f;
    info.rasterizer_state.depth_bias_constant_factor = desc.raster.depth_bias;
    info.rasterizer_state.depth_bias_slope_factor = desc.raster.slope_bias;
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    const DepthStencilState& d = desc.depth_stencil;
    info.depth_stencil_state.enable_depth_test = d.depth_test;
    info.depth_stencil_state.enable_depth_write = d.depth_write;
    info.depth_stencil_state.compare_op = ToSdl(d.depth_compare);
    info.depth_stencil_state.enable_stencil_test = d.stencil;
    info.depth_stencil_state.front_stencil_state = ToSdl(d.front);
    info.depth_stencil_state.back_stencil_state = ToSdl(d.back);
    info.depth_stencil_state.compare_mask = d.read_mask;
    info.depth_stencil_state.write_mask = d.write_mask;
    info.target_info.color_target_descriptions = colours;
    info.target_info.num_color_targets = desc.colour_count;
    info.target_info.has_depth_stencil_target = desc.depth_format != Format::kUnknown;
    info.target_info.depth_stencil_format = ToSdl(desc.depth_format);
    SDL_GPUGraphicsPipeline* handle = SDL_CreateGPUGraphicsPipeline(device_, &info);
    if (!handle) {
      LogError("sdlgpu: a pipeline could not be made: {}", SDL_GetError());
      return nullptr;
    }
    auto* pipeline = new SdlPipeline;
    pipeline->handle = handle;
    return pipeline;
  }

  void DestroySampler(Sampler* sampler) override {
    SDL_ReleaseGPUSampler(device_, HandleOf(sampler));
    delete static_cast<SdlSampler*>(sampler);
  }

  void DestroyShader(Shader* shader) override {
    SDL_ReleaseGPUShader(device_, HandleOf(shader));
    delete static_cast<SdlShader*>(shader);
  }

  void DestroyPipeline(GraphicsPipeline* pipeline) override {
    SDL_ReleaseGPUGraphicsPipeline(device_, HandleOf(pipeline));
    delete static_cast<SdlPipeline*>(pipeline);
  }

  ComputePipeline* MakeComputePipeline(std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) override {
    const std::string name(entry);
    SDL_GPUComputePipelineCreateInfo info = {};
    info.code_size = code.size();
    info.code = code.data();
    info.entrypoint = name.c_str();
    info.format = shader_format_;
    info.num_samplers = resources.textures;
    info.num_readonly_storage_buffers = resources.storage_buffers;
    info.num_readwrite_storage_buffers = resources.readwrite_storage_buffers;
    info.num_uniform_buffers = resources.uniform_buffers;
    info.threadcount_x = std::max(resources.threads[0], 1u);
    info.threadcount_y = std::max(resources.threads[1], 1u);
    info.threadcount_z = std::max(resources.threads[2], 1u);
    info.props = NameProperties(SDL_PROP_GPU_COMPUTEPIPELINE_CREATE_NAME_STRING, name);
    if (resources.acceleration_structures != 0) {
      if (!features_.ray_queries) {
        LogError("sdlgpu: compute pipeline {} traces rays on a device without ray queries", name);
        if (info.props) {
          SDL_DestroyProperties(info.props);
        }
        return nullptr;
      }
      if (!info.props) {
        info.props = SDL_CreateProperties();
      }
      SDL_SetNumberProperty(info.props, SDL_PROP_GPU_COMPUTEPIPELINE_CREATE_NUM_ACCELERATION_STRUCTURES_NUMBER, resources.acceleration_structures);
    }
    SDL_GPUComputePipeline* handle = SDL_CreateGPUComputePipeline(device_, &info);
    if (info.props) {
      SDL_DestroyProperties(info.props);
    }
    if (!handle) {
      LogError("sdlgpu: compute pipeline {}: {}", name, SDL_GetError());
      return nullptr;
    }
    auto* pipeline = new SdlComputePipeline;
    pipeline->resources = resources;
    pipeline->handle = handle;
    return pipeline;
  }

  void DestroyComputePipeline(ComputePipeline* pipeline) override {
    SDL_ReleaseGPUComputePipeline(device_, HandleOf(pipeline));
    delete static_cast<SdlComputePipeline*>(pipeline);
  }

 private:
  const char* DriverTitle() const {
    const std::string_view driver = driver_ ? driver_ : "";
    if (driver == "direct3d12") {
      return "Direct3D 12";
    }
    if (driver == "vulkan") {
      return "Vulkan";
    }
    if (driver == "metal") {
      return "Metal";
    }
    return driver_ ? driver_ : "an unknown driver";
  }

  static SDL_AssertState SDLCALL LogAssertion(const SDL_AssertData* data, void* user) {
    LogError("sdlgpu: SDL assertion failed: {} ({}:{})", data->condition, data->filename, data->linenum);
    return SDL_ASSERTION_ALWAYS_IGNORE;
  }

  // SDL's log while validation is on, each message once (a debug layer reports a misuse every frame it happens) and at
  // most kMostSdlMessages of them.
  static void SDLCALL LogSdlMessage(void* user, int category, SDL_LogPriority priority, const char* message) {
    static_cast<void>(user);
    static std::mutex mutex;
    static std::unordered_set<std::string> seen;
    {
      std::lock_guard lock(mutex);
      if (seen.size() > kMostSdlMessages || !seen.insert(message).second) {
        return;
      }
      if (seen.size() > kMostSdlMessages) {
        LogWarn("sdlgpu: {} messages from SDL logged; the rest are not", kMostSdlMessages);
        return;
      }
    }
    if (priority >= SDL_LOG_PRIORITY_ERROR) {
      LogError("sdlgpu: SDL (category {}): {}", category, message);
    } else if (priority >= SDL_LOG_PRIORITY_WARN) {
      LogWarn("sdlgpu: SDL (category {}): {}", category, message);
    } else {
      LogInfo("sdlgpu: SDL (category {}): {}", category, message);
    }
  }

  // SDL's name for a driver.
  static const char* SdlDriverName(Driver driver) {
    switch (driver) {
      case Driver::kD3D12: return "direct3d12";
      case Driver::kMetal: return "metal";
      default: return "vulkan";
    }
  }

  // Properties asking SDL for a device on the named driver, taking the shader formats the build writes, with ray
  // queries when asked (the DeTiP local change to SDL GPU: a device without them is still made). Destroyed by the caller.
  static SDL_PropertiesID DeviceProperties(bool validation, bool ray_queries, const char* name) {
    const SDL_PropertiesID props = SDL_CreateProperties();
    if (ray_queries) {
      SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_RAY_QUERY_BOOLEAN, true);
    }
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, validation);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_VERBOSE_BOOLEAN, false);
#ifdef DETIP_CLIP_IN_PIXEL_SHADER
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
#endif
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);
    SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, name);
    return props;
  }

  bool SupportsNatively(Format format, TextureType type, uint8_t usage) const {
    return SDL_GPUTextureSupportsFormat(device_, ToSdl(format), ToSdl(type), TextureUsageToSdl(usage));
  }

  // Whether a texture's texels only ever come from uploads, which can turn them into another format (block_transcode.h).
  static bool Transcodable(uint8_t usage) { return usage == kUsageSampled; }

  void ApplyPresentMode() {
    const bool vsync = vsync_.load(std::memory_order_relaxed);
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (!vsync) {
      if (SDL_WindowSupportsGPUPresentMode(device_, window_, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
        mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
      } else if (SDL_WindowSupportsGPUPresentMode(device_, window_, SDL_GPU_PRESENTMODE_MAILBOX)) {
        mode = SDL_GPU_PRESENTMODE_MAILBOX;
      }
    }
    if (!SDL_SetGPUSwapchainParameters(device_, window_, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode)) {
      LogWarn("sdlgpu: the present mode could not be set: {}", SDL_GetError());
    }
    present_mode_vsync_ = vsync;
  }

  std::shared_ptr<SdlBuffer> MakeBuffer(const BufferDesc& desc) {
    SDL_GPUBufferCreateInfo info = {};
    info.usage = BufferUsageToSdl(desc.usage);
    info.size = uint32_t(desc.size);
    info.props = NameProperties(SDL_PROP_GPU_BUFFER_CREATE_NAME_STRING, desc.name);
    SDL_GPUBuffer* handle = SDL_CreateGPUBuffer(device_, &info);
    if (info.props) {
      SDL_DestroyProperties(info.props);
    }
    if (!handle) {
      LogError("sdlgpu: a {} byte buffer ({}) could not be made: {}", desc.size, desc.name, SDL_GetError());
      return nullptr;
    }
    SDL_GPUDevice* device = device_;
    auto buffer = std::shared_ptr<SdlBuffer>(new SdlBuffer, [device](SdlBuffer* b) {
      SDL_ReleaseGPUBuffer(device, b->handle);
      delete b;
    });
    buffer->desc = desc;
    buffer->handle = handle;
    return buffer;
  }

  bool MakeTransfer(TransferBlock& block, uint32_t capacity) {
    SDL_GPUTransferBufferCreateInfo info = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, capacity, 0};
    block.transfer = SDL_CreateGPUTransferBuffer(device_, &info);
    block.capacity = capacity;
    block.used = 0;
    if (!block.transfer) {
      LogError("sdlgpu: a {} byte transfer buffer could not be made: {}", capacity, SDL_GetError());
      return false;
    }
    Map(block);
    return block.host != nullptr;
  }

  void Map(TransferBlock& block) {
    if (!block.host) {
      block.host = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(device_, block.transfer, false));
    }
  }

  void Unmap(TransferBlock& block) {
    if (block.host) {
      SDL_UnmapGPUTransferBuffer(device_, block.transfer);
      block.host = nullptr;
    }
  }

  // The staging a slot keeps once its frame is done: the blocks up to kStagingKeptBytes, the rest let go.
  void TrimStaging(FrameSlot& slot) {
    uint64_t kept = 0;
    size_t keep = 0;
    while (keep < slot.staging.size() && kept + slot.staging[keep].capacity <= kStagingKeptBytes) {
      kept += slot.staging[keep++].capacity;
    }
    for (size_t i = keep; i < slot.staging.size(); ++i) {
      Unmap(slot.staging[i]);
      SDL_ReleaseGPUTransferBuffer(device_, slot.staging[i].transfer);
    }
    slot.staging.resize(keep);
  }

  void MapUploads(FrameSlot& slot) {
    for (TransientBlock& block : slot.transient) {
      Map(block.staging);
    }
    for (TransferBlock& block : slot.staging) {
      Map(block);
    }
  }

  void UnmapUploads(FrameSlot& slot) {
    for (TransientBlock& block : slot.transient) {
      Unmap(block.staging);
    }
    for (TransferBlock& block : slot.staging) {
      Unmap(block);
    }
  }

  // The frame's commands so far submitted with their uploads, and the rest of the frame begun in a command buffer of its
  // own. The slot's fence comes with the frame's last command buffer, which ends after this one.
  void SubmitFramePart() {
    FrameSlot& slot = slots_[slot_index_];
    SDL_GPUCommandBuffer* part = commands_.Finish();
    UnmapUploads(slot);
    SubmitUploads(slot);
    if (!SDL_SubmitGPUCommandBuffer(part)) {
      LogError("sdlgpu: the frame's first part could not be submitted: {}", SDL_GetError());
    }
    MapUploads(slot);
    SDL_GPUCommandBuffer* rest = SDL_AcquireGPUCommandBuffer(device_);
    if (!rest) {
      LogError("sdlgpu: no command buffer: {}", SDL_GetError());
    }
    commands_.Begin(rest);
  }

  // A command buffer of its own, before the commands that need it: the transient memory copied to its GPU buffers, then
  // the uploads in the order they were asked for.
  void SubmitUploads(FrameSlot& slot) {
    const bool transient = std::any_of(slot.transient.begin(), slot.transient.end(), [](const TransientBlock& b) { return b.staging.used != b.staging.sent; });
    if (!transient && slot.texture_uploads.empty() && slot.buffer_uploads.empty()) {
      return;
    }
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device_);
    if (!commands) {
      LogError("sdlgpu: no command buffer for the frame's uploads: {}", SDL_GetError());
      return;
    }
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
    for (TransientBlock& block : slot.transient) {
      const uint32_t from = std::exchange(block.staging.sent, block.staging.used);
      if (from == block.staging.used) {
        continue;
      }
      const SDL_GPUTransferBufferLocation source = {block.staging.transfer, from};
      const SDL_GPUBufferRegion destination = {block.gpu->handle, from, block.staging.used - from};
      SDL_UploadToGPUBuffer(copy, &source, &destination, false);
    }
    for (const BufferUpload& upload : slot.buffer_uploads) {
      const SDL_GPUTransferBufferLocation source = {upload.transfer, upload.offset};
      SDL_UploadToGPUBuffer(copy, &source, &upload.region, false);
    }
    for (const TextureUpload& upload : slot.texture_uploads) {
      const SDL_GPUTextureTransferInfo source = {upload.transfer, upload.offset, upload.pixels_per_row, upload.rows};
      SDL_UploadToGPUTexture(copy, &source, &upload.region, false);
    }
    SDL_EndGPUCopyPass(copy);
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
      LogError("sdlgpu: the frame's uploads could not be submitted: {}", SDL_GetError());
    }
    slot.texture_uploads.clear();
    slot.buffer_uploads.clear();
  }

  // One timestamp set for each frame slot, or none at all when SDL GPU cannot make them.
  void MakeTimestamps() {
    for (FrameSlot& slot : slots_) {
      slot.timestamps = SDL_CreateGPUTimestampQueries(device_, kTimestampCapacity);
    }
    timestamps_ = std::ranges::all_of(slots_, [](const FrameSlot& slot) { return slot.timestamps != nullptr; });
    if (!timestamps_) {
      for (FrameSlot& slot : slots_) {
        SDL_ReleaseGPUTimestampQueries(device_, std::exchange(slot.timestamps, nullptr));
      }
      LogInfo("sdlgpu: no GPU timestamps on {}", driver_);
    }
  }

  // The slot's last frame's timestamps, its fence waited for, kept for LastTimestamps.
  void ReadTimestamps(FrameSlot& slot) {
    last_timestamps_.clear();
    const uint32_t written = std::exchange(slot.timestamps_written, 0);
    if (!slot.timestamps || written == 0) {
      return;
    }
    std::array<Uint64, kTimestampCapacity> ticks{};
    double nanoseconds_per_tick = 0.0;
    if (!SDL_GetGPUTimestampResults(device_, slot.timestamps, written, ticks.data(), &nanoseconds_per_tick)) {
      return;
    }
    for (uint32_t i = 0; i < written; ++i) {
      last_timestamps_.push_back(ticks[i] >= ticks[0] ? double(ticks[i] - ticks[0]) * nanoseconds_per_tick / 1e6 : 0.0);
    }
  }

 public:
  // A picture the GPU draws and only fragment shaders read: the next passes' vertices need not wait for it. The ray work
  // reads some from compute shaders, so none counts while it can run.
  bool FragmentOnly(const TextureDesc& desc) const {
    return !features_.ray_queries && (desc.usage & (kUsageColourTarget | kUsageDepthTarget)) != 0 && (desc.usage & kUsageVertexSampled) == 0;
  }

  void Timestamp(uint32_t index) {
    FrameSlot& slot = slots_[slot_index_];
    if (slot.timestamps && index < kTimestampCapacity && commands_.commands()) {
      SDL_WriteGPUTimestamp(commands_.commands(), slot.timestamps, index);
      slot.timestamps_written = std::max(slot.timestamps_written, index + 1);
    }
  }

 private:
  void ReleaseSlot(FrameSlot& slot) {
    SDL_ReleaseGPUTimestampQueries(device_, slot.timestamps);
    if (slot.fence) {
      SDL_ReleaseGPUFence(device_, slot.fence);
      slot.fence = nullptr;
    }
    for (TransientBlock& block : slot.transient) {
      Unmap(block.staging);
      SDL_ReleaseGPUTransferBuffer(device_, block.staging.transfer);
    }
    for (TransferBlock& block : slot.staging) {
      Unmap(block);
      SDL_ReleaseGPUTransferBuffer(device_, block.transfer);
    }
    slot = {};
  }

  const Surface& surface_;
  SDL_Window* window_ = nullptr;
  SDL_GPUDevice* device_ = nullptr;
  const char* driver_ = nullptr;
  std::string adapter_;
  SDL_GPUShaderFormat shader_format_ = SDL_GPU_SHADERFORMAT_INVALID;
  const char* shader_extension_ = "";
  std::atomic<bool> vsync_{true};
  bool present_mode_vsync_ = true;
  SdlCommandList commands_;
  SdlTexture swapchain_;
  bool swapchain_acquired_ = false;
  std::array<FrameSlot, kFrameSlots> slots_;
  uint32_t slot_index_ = 0;
  bool timestamps_ = false;
  std::vector<double> last_timestamps_;
};

// Logs, once, a drawn picture a vertex shader reads without its maker saying so: nothing waits for the drawing.
void SdlCommandList::CheckVertexTextures(std::span<const TextureBinding> textures) {
  static bool reported = false;
  const auto drawn = std::ranges::find_if(textures, [this](const TextureBinding& binding) { return binding.texture && device_.FragmentOnly(binding.texture->desc); });
  if (drawn != textures.end() && !std::exchange(reported, true)) {
    LogError("sdlgpu: a vertex shader reads {}, made without kUsageVertexSampled", drawn->texture->desc.name);
  }
}

void SdlCommandList::WriteTimestamp(uint32_t index) {
  EndPasses();
  device_.Timestamp(index);
}

void SdlCommandList::UploadTexture(const TextureRegion& to, std::span<const uint8_t> data) {
  if (!to.texture || data.empty()) {
    return;
  }
  const TextureDesc& desc = to.texture->desc;
  const uint32_t width = to.width ? to.width : std::max(desc.width >> to.level, 1u);
  const uint32_t height = to.height ? to.height : std::max(desc.height >> to.level, 1u);
  const bool transcoded = static_cast<const SdlTexture*>(to.texture)->transcoded;
  const uint32_t edge = InfoOf(transcoded ? TranscodedFormat(desc.format) : desc.format).block_edge;
  std::vector<uint8_t> turned;
  if (transcoded) {
    turned = Transcode(desc.format, width, height, data);
    data = turned;
  }
  SDL_GPUTransferBuffer* transfer = nullptr;
  uint32_t offset = 0;
  uint8_t* host = nullptr;
  if (!device_.StageBytes(data.size(), &transfer, &offset, &host)) {
    return;
  }
  std::memcpy(host, data.data(), data.size());
  TextureUpload upload;
  upload.transfer = transfer;
  upload.offset = offset;
  upload.pixels_per_row = (width + edge - 1) / edge * edge;
  upload.rows = (height + edge - 1) / edge * edge;
  upload.region.texture = HandleOf(to.texture);
  upload.region.mip_level = to.level;
  upload.region.layer = to.layer;
  upload.region.x = to.x;
  upload.region.y = to.y;
  upload.region.w = width;
  upload.region.h = height;
  upload.region.d = 1;
  upload.keep = to.texture->shared_from_this();
  device_.slot().texture_uploads.push_back(std::move(upload));
}

void SdlCommandList::UploadBuffer(Buffer* to, uint64_t offset, std::span<const uint8_t> data) {
  if (!to || data.empty()) {
    return;
  }
  SDL_GPUTransferBuffer* transfer = nullptr;
  uint32_t at = 0;
  uint8_t* host = nullptr;
  if (!device_.StageBytes(data.size(), &transfer, &at, &host)) {
    return;
  }
  std::memcpy(host, data.data(), data.size());
  BufferUpload upload;
  upload.transfer = transfer;
  upload.offset = at;
  upload.region = {HandleOf(to), uint32_t(offset), uint32_t(data.size())};
  upload.keep = to->shared_from_this();
  device_.slot().buffer_uploads.push_back(std::move(upload));
}

TransientSpan SdlCommandList::Allocate(uint64_t size, uint64_t alignment) {
  return size ? device_.AllocateTransient(size, std::max<uint64_t>(alignment, 4)) : TransientSpan{};
}

std::unique_ptr<Device> CreateDevice(const Surface& surface, const DeviceOptions& options, Driver driver, std::string* why) {
  auto device = std::make_unique<SdlDevice>(surface, options, driver);
  if (!device->Create(options, why)) {
    return nullptr;
  }
  return device;
}

// The drivers in the order tried. Vulkan first, where the GPU and its driver have it (on Windows SDL itself would take
// Direct3D 12 first, but through Vulkan the garden draws as fast as the old Direct3D 12 renderer did and through SDL's
// Direct3D 12 backend a sixth slower, docs/native_rhi.md 12), then Direct3D 12 on Windows; Metal first on Apple's
// systems.
#if defined(__APPLE__)
constexpr Driver kDrivers[] = {Driver::kMetal, Driver::kVulkan};
#elif defined(_WIN32)
constexpr Driver kDrivers[] = {Driver::kVulkan, Driver::kD3D12};
#else
constexpr Driver kDrivers[] = {Driver::kVulkan};
#endif

}  // namespace

const BackendEntry& Backend() {
  static const BackendEntry entry{"sdlgpu", kDrivers, false, CreateDevice};
  return entry;
}

}  // namespace detip::native::render::rhi::sdlgpu

#pragma once

// deko3d's objects behind the interface's (rhi.h), and how they are let go. A resource may be dropped on any thread and
// at any time, and the GPU may still be using it: its memory and descriptor wait in the graveyard until the frame it was
// dropped in has finished.

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "render/rhi/deko3d/deko3d_descriptors.h"
#include "render/rhi/deko3d/deko3d_memory.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::rhi::deko3d {

struct DekoTexture final : Texture {
  DkImage image{};
  Memory memory;
  std::optional<uint32_t> descriptor;  // when it is sampled
  // The render passes (CommandList::render_pass_serial) that last drew into it and last sampled it, for the barriers
  // between them (deko3d_commands.h).
  mutable uint64_t drawn = 0;
  mutable uint64_t sampled = 0;
};

struct DekoBuffer final : Buffer {
  Memory memory;
};

struct DekoSampler final : Sampler {
  uint32_t descriptor = 0;
};

struct DekoShader final : Shader {
  DkShader handle{};
  Memory code;
};

struct DekoComputePipeline final : ComputePipeline {
  DkShader handle{};
  Memory code;
};

// deko3d has no pipeline objects: a pipeline is the shaders and the states its draws need, bound one by one.
struct DekoPipeline final : GraphicsPipeline {
  const DekoShader* vertex = nullptr;
  const DekoShader* fragment = nullptr;
  DkPrimitive primitive = DkPrimitive_Triangles;
  std::array<DkVtxAttribState, kMaxVertexAttributes> attributes{};
  uint32_t attribute_count = 0;
  std::array<DkVtxBufferState, kMaxVertexBuffers> buffers{};
  uint32_t buffer_count = 0;
  DkRasterizerState rasterizer{};
  float depth_bias = 0.0f;
  float slope_bias = 0.0f;
  DkColorState colour{};
  DkColorWriteState colour_write{};
  std::array<DkBlendState, kMaxColourTargets> blend{};
  uint32_t blend_count = 0;  // up to the last target that blends
  std::vector<uint32_t> blend_alpha;  // commands that put the blend states right (deko3d_convert.h, AlphaBlendCommands)
  DkDepthStencilState depth_stencil{};
  uint8_t stencil_read_mask = 0xFF;
  uint8_t stencil_write_mask = 0xFF;
};

inline const DekoTexture* Of(const Texture* texture) { return static_cast<const DekoTexture*>(texture); }
inline const DekoBuffer* Of(const Buffer* buffer) { return static_cast<const DekoBuffer*>(buffer); }
inline const DekoSampler* Of(const Sampler* sampler) { return static_cast<const DekoSampler*>(sampler); }
inline const DekoShader* Of(const Shader* shader) { return static_cast<const DekoShader*>(shader); }
inline const DekoPipeline* Of(const GraphicsPipeline* pipeline) { return static_cast<const DekoPipeline*>(pipeline); }
inline const DekoComputePipeline* Of(const ComputePipeline* pipeline) { return static_cast<const DekoComputePipeline*>(pipeline); }

// One layer of one level of a texture, as a render target or for a copy. A volume's slices are named by the rectangle
// instead (SliceOf).
DkImageView ViewOf(const DekoTexture& texture, uint32_t layer, uint32_t level);
// The z coordinate `layer` stands for in a rectangle on ViewOf's view.
uint32_t SliceOf(const DekoTexture& texture, uint32_t layer);

// What deko3d makes textures and buffers from: null (logged) when there is no memory or descriptor left.
class ResourceMaker {
 public:
  ResourceMaker(DkDevice device, MemoryPools& pools, DescriptorSets& descriptors) : device_(device), pools_(&pools), descriptors_(&descriptors) {}

  std::unique_ptr<DekoTexture> MakeTexture(const TextureDesc& desc) const;
  std::unique_ptr<DekoBuffer> MakeBuffer(const BufferDesc& desc) const;

 private:
  DkDevice device_;
  MemoryPools* pools_;
  DescriptorSets* descriptors_;
};

// Resources let go, waiting for the GPU. Shared with the deleters of textures and buffers, so one dropped after the
// device is gone finds it closed and does nothing: the pools took all memory with them.
class Graveyard {
 public:
  Graveyard(MemoryPools& pools, DescriptorSets& descriptors) : pools_(&pools), descriptors_(&descriptors) {}

  // The device's thread: frame `frame` is being recorded from here on, and what is dropped may be used by it.
  void BeginFrame(uint64_t frame) { frame_.store(frame, std::memory_order_relaxed); }
  // The device's thread: every frame up to `frame` has finished.
  void Release(uint64_t frame);
  // The GPU is idle and the pools are about to go.
  void Close();

  // Any thread.
  void Bury(const DekoTexture& texture) { Bury({0, &pools_->images, texture.memory, texture.descriptor}); }
  void Bury(const DekoBuffer& buffer) { Bury({0, &pools_->buffers, buffer.memory, std::nullopt}); }

 private:
  struct Grave {
    uint64_t frame = 0;
    MemoryPool* pool = nullptr;
    Memory memory;
    std::optional<uint32_t> descriptor;
  };

  void Bury(Grave grave);

  MemoryPools* pools_;
  DescriptorSets* descriptors_;
  std::atomic<uint64_t> frame_{0};
  std::mutex mutex_;
  bool open_ = true;
  std::deque<Grave> graves_;  // by their frames
};

// A resource shared with the renderer, which goes to the graveyard when the last holder lets it go.
template <typename T>
std::shared_ptr<T> Share(std::unique_ptr<T> resource, const std::shared_ptr<Graveyard>& graveyard) {
  return std::shared_ptr<T>(resource.release(), [graveyard](T* dead) {
    graveyard->Bury(*dead);
    delete dead;
  });
}

}  // namespace detip::native::render::rhi::deko3d

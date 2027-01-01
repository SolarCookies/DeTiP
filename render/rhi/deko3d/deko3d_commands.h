#pragma once

// The frame's command list on deko3d (docs/native_rhi.md 7.5).
//
// deko3d orders nothing by itself but the drawing into one target, so the barriers are made here:
//
// * Render passes are counted (render_pass_serial). A texture remembers the pass that last drew into it and the last one
//   that sampled it, and the list remembers the last pass a barrier has put behind it: for the fragment stage, or for
//   everything. A texture is bound after a barrier when it was drawn into since, and a target drawn into again after
//   one when it was sampled since.
// * Copies run on an engine of their own. A run of them begins when the drawing before has finished, and what follows it
//   waits for all of it.
// * Compute passes begin when everything before has finished, and what follows them waits for their dispatches.

#include <array>
#include <cstdint>
#include <span>

#include "render/rhi/deko3d/deko3d_frame.h"
#include "render/rhi/deko3d/deko3d_resources.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::rhi::deko3d {

class DekoCommandList final : public CommandList {
 public:
  // What a slot is bound to that is given no texture or buffer, so a shader that reads it does no harm.
  struct Empty {
    DkResHandle texture = 0;
    DkBufExtents buffer{};
  };

  void SetEmpty(const Empty& empty) { empty_ = empty; }

  void Begin(FrameSlot& slot);
  // Ends whatever pass is open: the frame's commands, to submit.
  DkCmdList Finish();
  // Everything recorded from here on waits until the display has let the swapchain image go.
  void WaitAcquired();

  void BeginRenderPass(const RenderPassDesc& desc) override;
  void EndRenderPass() override { in_pass_ = false; }
  bool in_render_pass() const override { return in_pass_; }
  uint64_t render_pass_serial() const override { return serial_; }

  void SetPipeline(const GraphicsPipeline* pipeline) override;
  void SetViewport(const Viewport& viewport) override;
  void SetScissor(const Rect& rect) override;
  void SetStencilReference(uint8_t reference) override;
  void SetBlendConstants(const std::array<float, 4>& constants) override;
  void SetVertexBuffers(uint32_t first, std::span<const BufferBinding> buffers) override;
  void SetIndexBuffer(const BufferBinding& buffer, IndexFormat format) override;
  void SetTextures(Stage stage, uint32_t first_slot, std::span<const TextureBinding> textures) override;
  void SetStorageBuffers(Stage stage, uint32_t first_slot, std::span<const Buffer* const> buffers) override;
  void PushUniforms(Stage stage, uint32_t slot, const void* data, uint32_t bytes) override;
  void Draw(uint32_t vertex_count, uint32_t first_vertex, uint32_t instance_count) override;
  void DrawIndexed(uint32_t index_count, uint32_t first_index, int32_t vertex_offset, uint32_t instance_count) override;
  void DrawIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) override;
  void DrawIndexedIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) override;

  void CopyTexture(const TextureRegion& to, const TextureRegion& from) override;
  void BlitTexture(const TextureRegion& to, const TextureRegion& from) override;

  void BeginComputePass(std::span<const Buffer* const> written) override;
  void EndComputePass() override;
  void SetComputePipeline(const ComputePipeline* pipeline) override;
  void Dispatch(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) override;

  void UploadTexture(const TextureRegion& to, std::span<const uint8_t> data) override;
  void UploadBuffer(Buffer* to, uint64_t offset, std::span<const uint8_t> data) override;
  TransientSpan Allocate(uint64_t size, uint64_t alignment) override;
  void WriteTimestamp(uint32_t index) override;

 private:
  void EndPasses();
  void BeginCopies();
  void EndCopies();
  // A barrier with the texture caches emptied: the passes before the open one are behind it.
  void Barrier(DkBarrier mode, uint32_t invalidate = DkInvalidateFlags_Image);
  void BindStencil();

  Empty empty_;
  FrameSlot* slot_ = nullptr;
  DkCmdBuf commands_ = nullptr;

  uint64_t serial_ = 0;
  uint64_t behind_fragments_ = 0;   // the last pass whose drawing the fragment stage may sample
  uint64_t behind_everything_ = 0;  // the last pass whose drawing any stage may sample
  bool in_pass_ = false;
  bool in_compute_ = false;
  bool compute_writes_arguments_ = false;  // of indirect draws
  bool in_copies_ = false;
  bool copied_depth_ = false;

  // The open render pass's.
  const DekoPipeline* pipeline_ = nullptr;
  uint32_t target_width_ = 0;
  uint32_t target_height_ = 0;
  uint8_t stencil_reference_ = 0;
};

}  // namespace detip::native::render::rhi::deko3d

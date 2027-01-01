// The command list (deko3d_commands.h).

#include "render/rhi/deko3d/deko3d_commands.h"

#include <algorithm>
#include <cstring>

#include "render/render_log.h"
#include "render/rhi/deko3d/deko3d_convert.h"

namespace detip::native::render::rhi::deko3d {

namespace {

// Where a compute shader's written storage buffers begin among its storage buffers, after the read only ones: the
// bindings the shader tool writes (render/tools/shader_tool.cpp, kUamReadWriteStorageBase).
constexpr uint32_t kReadWriteStorageBase = kMaxStorageSlots;

// The widest render target the GPU has.
constexpr uint32_t kMaxTargetEdge = 16384;

static_assert(kReadWriteStorageBase + kMaxStorageSlots <= DK_NUM_STORAGE_BUFS && kMaxTextureSlots <= DK_NUM_TEXTURE_BINDINGS && kMaxUniformSlots <= DK_NUM_UNIFORM_BUFS);

DkBufExtents ExtentsOf(const Buffer* buffer, uint64_t offset = 0) {
  if (!buffer || offset >= buffer->desc.size) {
    return {};
  }
  return {Of(buffer)->memory.gpu + offset, uint32_t(buffer->desc.size - offset)};
}

uint32_t WidthOf(const TextureRegion& region) { return region.width ? region.width : std::max(region.texture->desc.width >> region.level, 1u); }
uint32_t HeightOf(const TextureRegion& region) { return region.height ? region.height : std::max(region.texture->desc.height >> region.level, 1u); }

}  // namespace

void DekoCommandList::Begin(FrameSlot& slot) {
  slot_ = &slot;
  slot.commands.Begin();
  commands_ = slot.commands.commands();
  in_pass_ = in_compute_ = in_copies_ = copied_depth_ = false;
}

DkCmdList DekoCommandList::Finish() {
  EndPasses();
  return slot_->commands.Finish();
}

void DekoCommandList::WaitAcquired() {
  EndPasses();
  dkCmdBufWaitFence(commands_, &slot_->acquired);
}

void DekoCommandList::EndPasses() {
  EndRenderPass();
  EndComputePass();
  EndCopies();
}

void DekoCommandList::Barrier(DkBarrier mode, uint32_t invalidate) {
  dkCmdBufBarrier(commands_, mode, invalidate);
  const uint64_t behind = in_pass_ ? serial_ - 1 : serial_;
  behind_fragments_ = behind;
  if (mode >= DkBarrier_Primitives) {
    behind_everything_ = behind;
  }
}

// ---- Render passes ----

void DekoCommandList::BeginRenderPass(const RenderPassDesc& desc) {
  EndPasses();
  const uint32_t colour_count = std::min(desc.colour_count, kMaxColourTargets);
  const uint64_t pass = serial_ + 1;
  std::array<DkImageView, kMaxColourTargets> colours;
  std::array<const DkImageView*, kMaxColourTargets> colour_views{};
  target_width_ = target_height_ = kMaxTargetEdge;
  bool complete = true;
  bool sampled = false;
  const auto target = [&](const Texture* texture, uint32_t layer, uint32_t level) {
    if (!texture) {
      complete = false;
      return DkImageView{};
    }
    target_width_ = std::min(target_width_, std::max(texture->desc.width >> level, 1u));
    target_height_ = std::min(target_height_, std::max(texture->desc.height >> level, 1u));
    sampled = sampled || Of(texture)->sampled > behind_fragments_;
    Of(texture)->drawn = pass;
    return ViewOf(*Of(texture), layer, level);
  };
  for (uint32_t i = 0; i < colour_count; ++i) {
    colours[i] = target(desc.colours[i].texture, desc.colours[i].layer, desc.colours[i].level);
    colour_views[i] = &colours[i];
  }
  const DkImageView depth = desc.depth.texture ? target(desc.depth.texture, 0, 0) : DkImageView{};
  if (sampled) {
    Barrier(DkBarrier_Fragments);
  }
  serial_ = pass;
  if (!complete) {
    LogError("deko3d: a render pass has a colour target without a texture");
    return;
  }
  in_pass_ = true;
  dkCmdBufBindRenderTargets(commands_, colour_views.data(), colour_count, desc.depth.texture ? &depth : nullptr);

  // What SDL GPU begins a pass with, but for the bindings.
  pipeline_ = nullptr;
  stencil_reference_ = 0;
  SetViewport({0.0f, 0.0f, float(target_width_), float(target_height_), 0.0f, 1.0f});
  SetScissor({0, 0, int32_t(target_width_), int32_t(target_height_)});  // which clears keep to as well
  SetBlendConstants({1.0f, 1.0f, 1.0f, 1.0f});

  for (uint32_t i = 0; i < colour_count; ++i) {
    if (desc.colours[i].load == LoadOp::kClear) {
      dkCmdBufClearColor(commands_, i, DkColorMask_RGBA, desc.colours[i].clear.data());
    }
  }
  if (desc.depth.texture) {
    const bool clear_stencil = InfoOf(desc.depth.texture->desc.format).stencil && desc.depth.stencil_load == LoadOp::kClear;
    dkCmdBufClearDepthStencil(commands_, desc.depth.load == LoadOp::kClear, desc.depth.clear_depth, clear_stencil ? 0xFF : 0, desc.depth.clear_stencil);
  }
}

void DekoCommandList::SetPipeline(const GraphicsPipeline* pipeline) {
  if (!in_pass_ || !pipeline || pipeline == pipeline_) {
    return;
  }
  const DekoPipeline& p = *Of(pipeline);
  pipeline_ = &p;
  const DkShader* shaders[] = {&p.vertex->handle, p.fragment ? &p.fragment->handle : nullptr};
  dkCmdBufBindShaders(commands_, DkStageFlag_GraphicsMask, shaders, p.fragment ? 2 : 1);
  dkCmdBufBindVtxAttribState(commands_, p.attributes.data(), p.attribute_count);
  dkCmdBufBindVtxBufferState(commands_, p.buffers.data(), p.buffer_count);
  dkCmdBufBindRasterizerState(commands_, &p.rasterizer);
  if (p.rasterizer.depthBiasEnableMask) {
    dkCmdBufSetDepthBias(commands_, p.depth_bias, 0.0f, p.slope_bias);
  }
  dkCmdBufBindColorState(commands_, &p.colour);
  dkCmdBufBindColorWriteState(commands_, &p.colour_write);
  if (p.blend_count) {
    dkCmdBufBindBlendStates(commands_, 0, p.blend.data(), p.blend_count);
    dkCmdBufReplayCmds(commands_, p.blend_alpha.data(), uint32_t(p.blend_alpha.size()));
  }
  dkCmdBufBindDepthStencilState(commands_, &p.depth_stencil);
  BindStencil();
}

void DekoCommandList::BindStencil() {
  if (pipeline_ && pipeline_->depth_stencil.stencilTestEnable) {
    dkCmdBufSetStencil(commands_, DkFace_FrontAndBack, pipeline_->stencil_write_mask, stencil_reference_, pipeline_->stencil_read_mask);
  }
}

void DekoCommandList::SetViewport(const Viewport& viewport) {
  if (in_pass_) {
    const DkViewport v = {viewport.x, viewport.y, viewport.width, viewport.height, viewport.min_depth, viewport.max_depth};
    dkCmdBufSetViewports(commands_, 0, &v, 1);
  }
}

void DekoCommandList::SetScissor(const Rect& rect) {
  if (in_pass_) {
    // Kept to the target: deko3d takes no negative corner, and 16 bits for each edge.
    const int64_t left = std::clamp<int64_t>(rect.x, 0, target_width_);
    const int64_t top = std::clamp<int64_t>(rect.y, 0, target_height_);
    const int64_t right = std::clamp<int64_t>(int64_t(rect.x) + rect.width, left, target_width_);
    const int64_t bottom = std::clamp<int64_t>(int64_t(rect.y) + rect.height, top, target_height_);
    const DkScissor scissor = {uint32_t(left), uint32_t(top), uint32_t(right - left), uint32_t(bottom - top)};
    dkCmdBufSetScissors(commands_, 0, &scissor, 1);
  }
}

void DekoCommandList::SetStencilReference(uint8_t reference) {
  if (in_pass_) {
    stencil_reference_ = reference;
    BindStencil();
  }
}

void DekoCommandList::SetBlendConstants(const std::array<float, 4>& constants) {
  if (in_pass_) {
    dkCmdBufSetBlendConst(commands_, constants[0], constants[1], constants[2], constants[3]);
  }
}

void DekoCommandList::SetVertexBuffers(uint32_t first, std::span<const BufferBinding> buffers) {
  if (!in_pass_ || first >= kMaxVertexBuffers) {
    return;
  }
  std::array<DkBufExtents, kMaxVertexBuffers> extents;
  const uint32_t count = uint32_t(std::min<size_t>(buffers.size(), kMaxVertexBuffers - first));
  for (uint32_t i = 0; i < count; ++i) {
    extents[i] = ExtentsOf(buffers[i].buffer, buffers[i].offset);
  }
  dkCmdBufBindVtxBuffers(commands_, first, extents.data(), count);
}

void DekoCommandList::SetIndexBuffer(const BufferBinding& buffer, IndexFormat format) {
  if (in_pass_ && buffer.buffer) {
    dkCmdBufBindIdxBuffer(commands_, format == IndexFormat::k16 ? DkIdxFormat_Uint16 : DkIdxFormat_Uint32, Of(buffer.buffer)->memory.gpu + buffer.offset);
  }
}

void DekoCommandList::SetTextures(Stage stage, uint32_t first_slot, std::span<const TextureBinding> textures) {
  if (!(stage == Stage::kCompute ? in_compute_ : in_pass_) || first_slot >= kMaxTextureSlots) {
    return;
  }
  std::array<DkResHandle, kMaxTextureSlots> handles;
  const uint32_t count = uint32_t(std::min<size_t>(textures.size(), kMaxTextureSlots - first_slot));
  const uint64_t behind = stage == Stage::kFragment ? behind_fragments_ : behind_everything_;
  bool drawn = false;
  for (uint32_t i = 0; i < count; ++i) {
    const DekoTexture* texture = Of(textures[i].texture);
    if (!texture || !texture->descriptor || !textures[i].sampler) {
      handles[i] = empty_.texture;
      continue;
    }
    handles[i] = dkMakeTextureHandle(*texture->descriptor, Of(textures[i].sampler)->descriptor);
    drawn = drawn || texture->drawn > behind;
    texture->sampled = serial_;
  }
  if (drawn) {
    Barrier(stage == Stage::kFragment ? DkBarrier_Fragments : DkBarrier_Primitives);
  }
  dkCmdBufBindTextures(commands_, ToDk(stage), first_slot, handles.data(), count);
}

void DekoCommandList::SetStorageBuffers(Stage stage, uint32_t first_slot, std::span<const Buffer* const> buffers) {
  if (!(stage == Stage::kCompute ? in_compute_ : in_pass_) || first_slot >= kMaxStorageSlots) {
    return;
  }
  std::array<DkBufExtents, kMaxStorageSlots> extents;
  const uint32_t count = uint32_t(std::min<size_t>(buffers.size(), kMaxStorageSlots - first_slot));
  for (uint32_t i = 0; i < count; ++i) {
    extents[i] = buffers[i] ? ExtentsOf(buffers[i]) : empty_.buffer;
  }
  dkCmdBufBindStorageBuffers(commands_, ToDk(stage), first_slot, extents.data(), count);
}

void DekoCommandList::PushUniforms(Stage stage, uint32_t slot, const void* data, uint32_t bytes) {
  // Memory of the frame, new for each push, so the draws before keep what they were given.
  if (slot >= kMaxUniformSlots || bytes == 0) {
    return;
  }
  const uint32_t size = uint32_t(AlignUp(bytes, DK_UNIFORM_BUF_ALIGNMENT));
  if (const LinearMemory::Piece piece = slot_->transient.Allocate(size, DK_UNIFORM_BUF_ALIGNMENT)) {
    std::memcpy(piece.host, data, bytes);
    dkCmdBufBindUniformBuffer(commands_, ToDk(stage), slot, piece.gpu, size);
  }
}

void DekoCommandList::Draw(uint32_t vertex_count, uint32_t first_vertex, uint32_t instance_count) {
  if (in_pass_ && pipeline_ && vertex_count && instance_count) {
    dkCmdBufDraw(commands_, pipeline_->primitive, vertex_count, instance_count, first_vertex, 0);
  }
}

void DekoCommandList::DrawIndexed(uint32_t index_count, uint32_t first_index, int32_t vertex_offset, uint32_t instance_count) {
  if (in_pass_ && pipeline_ && index_count && instance_count) {
    dkCmdBufDrawIndexed(commands_, pipeline_->primitive, index_count, instance_count, first_index, vertex_offset, 0);
  }
}

// deko3d's records are laid out as the interface's are.
void DekoCommandList::DrawIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) {
  if (in_pass_ && pipeline_ && arguments) {
    for (uint32_t i = 0; i < count; ++i) {
      dkCmdBufDrawIndirect(commands_, pipeline_->primitive, Of(arguments)->memory.gpu + offset + i * sizeof(DkDrawIndirectData));
    }
  }
}

void DekoCommandList::DrawIndexedIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) {
  if (in_pass_ && pipeline_ && arguments) {
    for (uint32_t i = 0; i < count; ++i) {
      dkCmdBufDrawIndexedIndirect(commands_, pipeline_->primitive, Of(arguments)->memory.gpu + offset + i * sizeof(DkDrawIndexedIndirectData));
    }
  }
}

// ---- Copies ----

void DekoCommandList::BeginCopies() {
  if (!in_copies_) {
    EndRenderPass();
    EndComputePass();
    Barrier(DkBarrier_Primitives);
    in_copies_ = true;
  }
}

void DekoCommandList::EndCopies() {
  if (in_copies_) {
    // Only a full barrier waits for the copy engine. What culls hidden depth coarsely knows nothing of depth copied.
    Barrier(DkBarrier_Full, DkInvalidateFlags_Image | (copied_depth_ ? DkInvalidateFlags_Zcull : 0));
    in_copies_ = false;
    copied_depth_ = false;
  }
}

void DekoCommandList::CopyTexture(const TextureRegion& to, const TextureRegion& from) {
  if (!to.texture || !from.texture) {
    return;
  }
  const FormatInfo& format = InfoOf(from.texture->desc.format);
  const uint32_t source_slice = SliceOf(*Of(from.texture), from.layer);
  if (source_slice != 0 || format.block_bytes != InfoOf(to.texture->desc.format).block_bytes || format.block_edge != InfoOf(to.texture->desc.format).block_edge) {
    // deko3d 0.5.0 copies out of a volume's first slice whatever the rectangle says.
    LogError("deko3d: cannot copy {} to {}", from.texture->desc.name, to.texture->desc.name);
    return;
  }
  BeginCopies();
  const DkImageView source = ViewOf(*Of(from.texture), from.layer, from.level);
  const DkImageView destination = ViewOf(*Of(to.texture), to.layer, to.level);
  // The copy engine counts in blocks, and deko3d leaves that to its caller here.
  const uint32_t edge = format.block_edge;
  const uint32_t width = uint32_t(AlignUp(WidthOf(from), edge)) / edge;
  const uint32_t height = uint32_t(AlignUp(HeightOf(from), edge)) / edge;
  const DkImageRect source_rect = {from.x / edge, from.y / edge, 0, width, height, 1};
  const DkImageRect destination_rect = {to.x / edge, to.y / edge, SliceOf(*Of(to.texture), to.layer), width, height, 1};
  dkCmdBufCopyImage(commands_, &source, &source_rect, &destination, &destination_rect, 0);
  copied_depth_ = copied_depth_ || format.depth;
}

void DekoCommandList::BlitTexture(const TextureRegion& to, const TextureRegion& from) {
  if (!to.texture || !from.texture) {
    return;
  }
  if (!CanBlit(to.texture->desc.format, from.texture->desc.format) || to.texture->desc.type == TextureType::k3D || from.texture->desc.type == TextureType::k3D) {
    LogError("deko3d: cannot scale {} into {}", from.texture->desc.name, to.texture->desc.name);
    return;
  }
  // The 2D engine and the copy engine do not wait for one another, so a blit is a run of its own.
  EndCopies();
  BeginCopies();
  const DkImageView source = ViewOf(*Of(from.texture), from.layer, from.level);
  const DkImageView destination = ViewOf(*Of(to.texture), to.layer, to.level);
  const DkImageRect source_rect = {from.x, from.y, 0, WidthOf(from), HeightOf(from), 1};
  const DkImageRect destination_rect = {to.x, to.y, 0, WidthOf(to), HeightOf(to), 1};
  dkCmdBufBlitImage(commands_, &source, &source_rect, &destination, &destination_rect, DkBlitFlag_ModeBlit | DkBlitFlag_FilterLinear, 0);
  EndCopies();
}

// ---- Compute ----

void DekoCommandList::BeginComputePass(std::span<const Buffer* const> written) {
  EndPasses();
  Barrier(DkBarrier_Primitives);
  std::array<DkBufExtents, kMaxStorageSlots> extents;
  const uint32_t count = uint32_t(std::min<size_t>(written.size(), kMaxStorageSlots));
  compute_writes_arguments_ = false;
  for (uint32_t i = 0; i < count; ++i) {
    extents[i] = written[i] ? ExtentsOf(written[i]) : empty_.buffer;
    compute_writes_arguments_ = compute_writes_arguments_ || (written[i] && (written[i]->desc.usage & kUsageIndirect));
  }
  dkCmdBufBindStorageBuffers(commands_, DkStage_Compute, kReadWriteStorageBase, extents.data(), count);
  in_compute_ = true;
}

void DekoCommandList::EndComputePass() {
  if (in_compute_) {
    // The arguments of an indirect draw are read as commands are, ahead of the drawing: only a full barrier holds that
    // back.
    Barrier(compute_writes_arguments_ ? DkBarrier_Full : DkBarrier_Primitives, DkInvalidateFlags_Image | DkInvalidateFlags_Shader);
    in_compute_ = false;
  }
}

void DekoCommandList::SetComputePipeline(const ComputePipeline* pipeline) {
  if (in_compute_ && pipeline) {
    const DkShader* shader = &Of(pipeline)->handle;
    dkCmdBufBindShaders(commands_, DkStageFlag_Compute, &shader, 1);
  }
}

void DekoCommandList::Dispatch(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) {
  if (in_compute_ && groups_x && groups_y && groups_z) {
    dkCmdBufDispatchCompute(commands_, groups_x, groups_y, groups_z);
  }
}

// ---- Uploads, transient memory, timestamps ----

void DekoCommandList::UploadTexture(const TextureRegion& to, std::span<const uint8_t> data) {
  if (to.texture && !data.empty()) {
    slot_->uploads.Upload(to, data);
  }
}

void DekoCommandList::UploadBuffer(Buffer* to, uint64_t offset, std::span<const uint8_t> data) {
  if (to && !data.empty()) {
    slot_->uploads.Upload(*Of(to), offset, data);
  }
}

TransientSpan DekoCommandList::Allocate(uint64_t size, uint64_t alignment) {
  if (size == 0) {
    return {};
  }
  const LinearMemory::Piece piece = slot_->transient.Allocate(size, std::max<uint64_t>(alignment, 4));
  if (!piece) {
    return {};
  }
  return {piece.buffer, piece.offset, piece.host, size};
}

void DekoCommandList::WriteTimestamp(uint32_t index) {
  if (!slot_->timestamps || index >= kTimestampCapacity) {
    return;
  }
  EndCopies();
  dkCmdBufReportCounter(commands_, DkCounter_Timestamp, slot_->timestamps.gpu + index * kTimestampBytes);
  slot_->timestamps_written = std::max(slot_->timestamps_written, index + 1);
}

}  // namespace detip::native::render::rhi::deko3d

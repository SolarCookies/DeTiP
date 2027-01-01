// A frame's memory and uploads (deko3d_frame.h).

#include "render/rhi/deko3d/deko3d_frame.h"

#include <algorithm>
#include <cstring>

#include "render/render_log.h"

namespace detip::native::render::rhi::deko3d {

namespace {

constexpr uint32_t kCommandChunkBytes = 256u << 10;
constexpr uint32_t kTransientBlockBytes = 8u << 20;
constexpr uint32_t kStagingBlockBytes = 16u << 20;
// What a LinearMemory keeps from one frame to the next.
constexpr uint64_t kKeptBytes = 32u << 20;
// The most a frame stages before its uploads so far are run and waited for: a level's load uploads hundreds of
// megabytes at once.
constexpr uint64_t kMostStagedBytes = 128u << 20;
constexpr uint32_t kStagingAlignment = 64;

}  // namespace

CommandRecorder::CommandRecorder(DkDevice device, MemoryPool& pool) : pool_(pool) {
  DkCmdBufMaker maker;
  dkCmdBufMakerDefaults(&maker, device);
  maker.userData = this;
  maker.cbAddMem = AddMemory;
  commands_ = dkCmdBufCreate(&maker);
}

CommandRecorder::~CommandRecorder() {
  dkCmdBufDestroy(commands_);
  for (const Memory& chunk : chunks_) {
    pool_.Free(chunk);
  }
}

void CommandRecorder::Begin() {
  dkCmdBufClear(commands_);
  next_chunk_ = 0;
  AddMemory(this, commands_, DK_CMDMEM_ALIGNMENT);
}

// deko3d asks for `bytes` more to go on recording: the next chunk that holds them, of the ones there or a new one. With
// none to give, deko3d reports it and stops the program: a frame cannot be recorded without memory.
void CommandRecorder::AddMemory(void* user, DkCmdBuf commands, size_t bytes) {
  auto& self = *static_cast<CommandRecorder*>(user);
  while (self.next_chunk_ < self.chunks_.size() && self.chunks_[self.next_chunk_].size < bytes) {
    ++self.next_chunk_;
  }
  if (self.next_chunk_ == self.chunks_.size()) {
    const Memory chunk = self.pool_.Allocate(std::max<uint64_t>(bytes, kCommandChunkBytes), DK_CMDMEM_ALIGNMENT);
    if (!chunk) {
      return;
    }
    self.chunks_.push_back(chunk);
  }
  const Memory& chunk = self.chunks_[self.next_chunk_++];
  dkCmdBufAddMemory(commands, chunk.block, chunk.offset, chunk.size);
}

LinearMemory::~LinearMemory() {
  for (const auto& block : blocks_) {
    pool_.Free(block->memory);
  }
}

LinearMemory::Piece LinearMemory::Allocate(uint64_t size, uint64_t alignment) {
  // The blocks begin at a multiple of any alignment asked for, so offsets align as addresses do.
  for (; current_ < blocks_.size(); ++current_, position_ = 0) {
    if (AlignUp(position_, alignment) + size <= blocks_[current_]->memory.size) {
      break;
    }
  }
  if (current_ == blocks_.size()) {
    auto block = std::make_unique<DekoBuffer>();
    block->memory = pool_.Allocate(std::max<uint64_t>(size, block_bytes_), DK_MEMBLOCK_ALIGNMENT);
    if (!block->memory) {
      return {};
    }
    block->desc.size = block->memory.size;
    block->desc.usage = kUsageVertex | kUsageIndex | kUsageStorage | kUsageIndirect;
    block->desc.name = name_;
    blocks_.push_back(std::move(block));
    position_ = 0;
  }
  const DekoBuffer& block = *blocks_[current_];
  const uint64_t offset = AlignUp(position_, alignment);
  position_ = offset + size;
  used_ += size;
  return {&block, offset, block.memory.cpu + offset, block.memory.gpu + offset};
}

void LinearMemory::Reset() {
  current_ = 0;
  position_ = 0;
  used_ = 0;
  uint64_t kept = 0;
  std::erase_if(blocks_, [&](const std::unique_ptr<DekoBuffer>& block) {
    kept += block->memory.size;
    if (kept <= kKeptBytes) {
      return false;
    }
    kept -= block->memory.size;
    pool_.Free(block->memory);
    return true;
  });
}

Uploader::Uploader(DkDevice device, DkQueue queue, MemoryPools& pools) : queue_(queue), recorder_(device, pools.host), staging_(pools.host, kStagingBlockBytes, "staging") {}

void Uploader::Begin() {
  recorder_.Begin();
  staging_.Reset();
  copies_ = false;
}

void Uploader::Upload(const TextureRegion& to, std::span<const uint8_t> data) {
  const DekoTexture& texture = *Of(to.texture);
  const TextureDesc& desc = texture.desc;
  const FormatInfo& format = InfoOf(desc.format);
  const uint32_t width = to.width ? to.width : std::max(desc.width >> to.level, 1u);
  const uint32_t height = to.height ? to.height : std::max(desc.height >> to.level, 1u);
  const uint64_t row_bytes = AlignUp(width, format.block_edge) / format.block_edge * format.block_bytes;
  const uint64_t bytes = AlignUp(height, format.block_edge) / format.block_edge * row_bytes;
  if (data.size() < bytes) {
    LogError("deko3d: {} bytes for {}x{} texels of {}, which take {}", data.size(), width, height, desc.name, bytes);
    return;
  }
  const LinearMemory::Piece source = Stage(data.first(bytes));
  if (!source) {
    return;
  }
  const DkImageView view = ViewOf(texture, to.layer, to.level);
  const DkImageRect rect = {to.x, to.y, SliceOf(texture, to.layer), width, height, 1};
  const DkCopyBuf from = {source.gpu, uint32_t(row_bytes), 0};
  dkCmdBufCopyBufferToImage(recorder_.commands(), &from, &view, &rect, 0);
}

void Uploader::Upload(const DekoBuffer& to, uint64_t offset, std::span<const uint8_t> data) {
  if (offset + data.size() > to.desc.size) {
    LogError("deko3d: {} bytes at {} do not fit in {} ({} bytes)", data.size(), offset, to.desc.name, to.desc.size);
    return;
  }
  if (const LinearMemory::Piece source = Stage(data)) {
    dkCmdBufCopyBuffer(recorder_.commands(), source.gpu, to.memory.gpu + offset, uint32_t(data.size()));
  }
}

DkCmdList Uploader::Finish(DescriptorSets& descriptors, bool new_code) {
  // No frame before waits for this: a descriptor's slot is given out again only once the GPU is done with its last
  // texture, so what still runs never looks at the ones written here.
  const DkCmdBuf commands = recorder_.commands();
  const bool new_descriptors = descriptors.Write(commands);
  if (copies_ || new_descriptors || new_code) {
    dkCmdBufBarrier(commands, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_Shader | DkInvalidateFlags_Descriptors | DkInvalidateFlags_L2Cache);
  }
  return recorder_.Finish();
}

LinearMemory::Piece Uploader::Stage(std::span<const uint8_t> data) {
  if (copies_ && staging_.used() + data.size() > kMostStagedBytes) {
    Flush();
  }
  const LinearMemory::Piece piece = staging_.Allocate(data.size(), kStagingAlignment);
  if (!piece) {
    return {};
  }
  std::memcpy(piece.host, data.data(), data.size());
  if (!copies_) {
    // The frames before may still read what the copies are about to write, and the copy engine waits for nobody.
    dkCmdBufBarrier(recorder_.commands(), DkBarrier_Full, 0);
    copies_ = true;
  }
  return piece;
}

void Uploader::Flush() {
  dkQueueSubmitCommands(queue_, recorder_.Finish());
  dkQueueWaitIdle(queue_);
  Begin();
}

// The timestamps' memory goes with its pool.
FrameSlot::FrameSlot(DkDevice device, DkQueue queue, MemoryPools& pools) : commands(device, pools.host), transient(pools.host, kTransientBlockBytes, "transient"), uploads(device, queue, pools), timestamps(pools.readback.Allocate(kTimestampCapacity * kTimestampBytes, kTimestampBytes)) {}

}  // namespace detip::native::render::rhi::deko3d

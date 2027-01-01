// The memory pools (deko3d_memory.h): the best fitting free piece of any block, split as needed.

#include "render/rhi/deko3d/deko3d_memory.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <limits>

#include "render/render_log.h"

namespace detip::native::render::rhi::deko3d {

namespace {

constexpr uint32_t kMegabyte = 1u << 20;

}  // namespace

MemoryPool::~MemoryPool() {
  while (!blocks_.empty()) {
    DestroyBlock(blocks_.begin()->first);
  }
}

Memory MemoryPool::Allocate(uint64_t size, uint32_t alignment) {
  // Sizes keep to the alignment, so small pieces do not leave gaps too odd to use again.
  const uint64_t wanted = AlignUp(std::max<uint64_t>(size, 1), alignment);
  std::lock_guard lock(mutex_);
  auto found = free_.end();
  uint32_t start = 0;
  const auto fit = [&] {
    if (wanted > std::numeric_limits<uint32_t>::max()) {
      return false;
    }
    for (found = free_.lower_bound({uint32_t(wanted), nullptr, 0}); found != free_.end(); ++found) {
      const auto& [piece_size, block, offset] = *found;
      start = uint32_t(AlignUp(offset, alignment));
      if (start - offset + wanted <= piece_size) {
        return true;
      }
    }
    return false;
  };
  if (!fit() && (!AddBlock(wanted) || !fit())) {
    LogError("deko3d: no memory for {} KB in the {} pool", (wanted + 1023) / 1024, desc_.name);
    return {};
  }
  const auto [piece_size, handle, offset] = *found;
  Block& block = blocks_[handle];
  empty_blocks_ -= piece_size == block.size ? 1 : 0;
  RemoveFree(handle, block, offset);
  const uint32_t end = start + uint32_t(wanted);
  if (start != offset) {
    AddFree(handle, block, offset, start - offset);
  }
  if (end != offset + piece_size) {
    AddFree(handle, block, end, offset + piece_size - end);
  }
  Memory memory;
  memory.block = handle;
  memory.offset = start;
  memory.size = uint32_t(wanted);
  memory.gpu = dkMemBlockGetGpuAddr(handle) + start;
  if (auto* cpu = static_cast<uint8_t*>(dkMemBlockGetCpuAddr(handle))) {
    memory.cpu = cpu + start;
  }
  return memory;
}

void MemoryPool::Free(const Memory& memory) {
  if (!memory) {
    return;
  }
  std::lock_guard lock(mutex_);
  Block& block = blocks_[memory.block];
  uint32_t offset = memory.offset;
  uint32_t size = memory.size;
  auto next = block.free.lower_bound(offset);
  if (next != block.free.end() && next->first == offset + size) {
    size += next->second;
    RemoveFree(memory.block, block, next->first);
  }
  auto before = block.free.lower_bound(offset);
  if (before != block.free.begin() && std::prev(before)->first + std::prev(before)->second == offset) {
    offset = std::prev(before)->first;
    size += std::prev(before)->second;
    RemoveFree(memory.block, block, offset);
  }
  AddFree(memory.block, block, offset, size);
  if (size != block.size) {
    return;
  }
  ++empty_blocks_;
  if (!desc_.keeps_blocks && (empty_blocks_ > 1 || block.size > desc_.block_bytes)) {
    --empty_blocks_;
    DestroyBlock(memory.block);
  }
}

// A block that holds `size` bytes. Its storage is taken here and not by deko3d, which stops the program when there is
// none.
DkMemBlock MemoryPool::AddBlock(uint64_t size) {
  const uint64_t bytes = AlignUp(std::max<uint64_t>(size + desc_.tail_bytes, desc_.block_bytes), DK_MEMBLOCK_ALIGNMENT);
  void* storage = bytes <= std::numeric_limits<uint32_t>::max() ? std::aligned_alloc(DK_MEMBLOCK_ALIGNMENT, size_t(bytes)) : nullptr;
  if (!storage) {
    return nullptr;
  }
  DkMemBlockMaker maker;
  dkMemBlockMakerDefaults(&maker, device_, uint32_t(bytes));
  maker.flags = desc_.flags;
  maker.storage = storage;
  const DkMemBlock handle = dkMemBlockCreate(&maker);
  if (!handle) {
    std::free(storage);
    return nullptr;
  }
  Block& block = blocks_[handle];
  block.storage = storage;
  block.size = uint32_t(bytes) - desc_.tail_bytes;
  AddFree(handle, block, 0, block.size);
  ++empty_blocks_;
  return handle;
}

void MemoryPool::DestroyBlock(DkMemBlock handle) {
  const auto found = blocks_.find(handle);
  for (const auto& [offset, size] : found->second.free) {
    free_.erase({size, handle, offset});
  }
  dkMemBlockDestroy(handle);
  std::free(found->second.storage);
  blocks_.erase(found);
}

void MemoryPool::AddFree(DkMemBlock handle, Block& block, uint32_t offset, uint32_t size) {
  block.free.emplace(offset, size);
  free_.emplace(size, handle, offset);
}

void MemoryPool::RemoveFree(DkMemBlock handle, Block& block, uint32_t offset) {
  const auto found = block.free.find(offset);
  free_.erase({found->second, handle, offset});
  block.free.erase(found);
}

MemoryPools::MemoryPools(DkDevice device)
    : images(device, {"image", DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image, 32 * kMegabyte}),
      buffers(device, {"buffer", DkMemBlockFlags_GpuCached, 16 * kMegabyte}),
      host(device, {"host", DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached, 16 * kMegabyte}),
      readback(device, {"read back", DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached, 1 * kMegabyte}),
      // deko3d never uses a freed code block's addresses again, so the blocks stay. The shader cores read ahead of the
      // code they run, which the bytes at a block's end are for.
      code(device, {"shader code", DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code, 2 * kMegabyte, DK_SHADER_CODE_UNUSABLE_SIZE, true}) {}

}  // namespace detip::native::render::rhi::deko3d

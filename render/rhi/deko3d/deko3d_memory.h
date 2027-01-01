#pragma once

// The memory deko3d's objects live in (docs/native_rhi.md 7.5). deko3d gives out memory in blocks (DkMemBlock) of whole
// 4 KB pages, each a kernel object with GPU mappings of its own: too slow and too coarse for a texture or buffer each. A
// MemoryPool takes large blocks and hands out pieces of them; there is a pool for each way the CPU and the GPU see the
// memory (MemoryPools).

#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <tuple>

#include <deko3d.h>

namespace detip::native::render::rhi::deko3d {

constexpr uint64_t AlignUp(uint64_t value, uint64_t alignment) {
  return (value + alignment - 1) / alignment * alignment;
}

// A piece of a pool's block. Empty (false) when it could not be had.
struct Memory {
  DkMemBlock block = nullptr;
  uint32_t offset = 0;
  uint32_t size = 0;
  DkGpuAddr gpu = 0;       // for buffers; an image has an address of its own (dkImageInitialize)
  uint8_t* cpu = nullptr;  // null where the CPU cannot see it
  explicit operator bool() const { return block != nullptr; }
};

struct PoolDesc {
  const char* name = "";     // for the log
  uint32_t flags = 0;        // DkMemBlockFlags
  uint32_t block_bytes = 0;  // a larger piece gets a block of its own
  uint32_t tail_bytes = 0;   // bytes at a block's end that hold nothing
  bool keeps_blocks = false;  // else blocks with nothing left in them go, all but one
};

// Any thread.
class MemoryPool {
 public:
  MemoryPool(DkDevice device, const PoolDesc& desc) : device_(device), desc_(desc) {}
  ~MemoryPool();
  MemoryPool(const MemoryPool&) = delete;
  MemoryPool& operator=(const MemoryPool&) = delete;

  // `alignment` is a power of two. Empty (logged) when the console has no memory left.
  Memory Allocate(uint64_t size, uint32_t alignment);
  void Free(const Memory& memory);

 private:
  // The free pieces of a block by their offsets, so a piece freed joins its neighbours.
  struct Block {
    void* storage = nullptr;
    uint32_t size = 0;  // without the tail
    std::map<uint32_t, uint32_t> free;
  };
  using FreePiece = std::tuple<uint32_t, DkMemBlock, uint32_t>;  // size, block, offset

  DkMemBlock AddBlock(uint64_t size);
  void DestroyBlock(DkMemBlock handle);
  void AddFree(DkMemBlock handle, Block& block, uint32_t offset, uint32_t size);
  void RemoveFree(DkMemBlock handle, Block& block, uint32_t offset);

  DkDevice device_;
  PoolDesc desc_;
  std::mutex mutex_;
  std::map<DkMemBlock, Block> blocks_;
  std::set<FreePiece> free_;  // the smallest first
  uint32_t empty_blocks_ = 0;
};

// The device's pools.
struct MemoryPools {
  explicit MemoryPools(DkDevice device);

  MemoryPool images;    // textures and render targets: the GPU's alone, in its own block layouts
  MemoryPool buffers;   // vertex, index and storage buffers, descriptors: the GPU's alone
  MemoryPool host;      // written by the CPU past its cache, read by the GPU: commands, transient memory, staging
  MemoryPool readback;  // written by the GPU past its cache, read by the CPU: read backs, timestamps
  MemoryPool code;      // shader code
};

}  // namespace detip::native::render::rhi::deko3d

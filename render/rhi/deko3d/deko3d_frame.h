#pragma once

// What a frame in flight is recorded into (docs/native_rhi.md 7.5): command memory, the memory the CPU writes for the
// GPU to read once, and the uploads that run ahead of the frame's commands. Each frame slot has its own, used again once
// its fence has passed.

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "render/rhi/deko3d/deko3d_descriptors.h"
#include "render/rhi/deko3d/deko3d_memory.h"
#include "render/rhi/deko3d/deko3d_resources.h"

namespace detip::native::render::rhi::deko3d {

// A command buffer and the memory its commands go into, taken in chunks as it fills.
class CommandRecorder {
 public:
  CommandRecorder(DkDevice device, MemoryPool& pool);
  ~CommandRecorder();
  CommandRecorder(const CommandRecorder&) = delete;
  CommandRecorder& operator=(const CommandRecorder&) = delete;

  // A new recording over the last one, which the GPU has finished.
  void Begin();
  DkCmdBuf commands() const { return commands_; }
  // Everything recorded since Begin, to submit.
  DkCmdList Finish() { return dkCmdBufFinishList(commands_); }

 private:
  static void AddMemory(void* user, DkCmdBuf commands, size_t bytes);

  MemoryPool& pool_;
  DkCmdBuf commands_ = nullptr;
  std::vector<Memory> chunks_;
  size_t next_chunk_ = 0;
};

// Memory handed out from front to back and taken back all at once.
class LinearMemory {
 public:
  // A piece: `host` is written by the CPU, the GPU reads it at `gpu`, which is `offset` in `buffer`. Empty (logged)
  // when it could not be had.
  struct Piece {
    const DekoBuffer* buffer = nullptr;
    uint64_t offset = 0;
    uint8_t* host = nullptr;
    DkGpuAddr gpu = 0;
    explicit operator bool() const { return host != nullptr; }
  };

  LinearMemory(MemoryPool& pool, uint32_t block_bytes, const char* name) : pool_(pool), block_bytes_(block_bytes), name_(name) {}
  ~LinearMemory();
  LinearMemory(const LinearMemory&) = delete;
  LinearMemory& operator=(const LinearMemory&) = delete;

  Piece Allocate(uint64_t size, uint64_t alignment);
  // Everything handed out is free again; memory a busy frame took beyond what is worth keeping goes back to the pool.
  void Reset();
  // Bytes handed out since the last Reset.
  uint64_t used() const { return used_; }

 private:
  MemoryPool& pool_;
  uint32_t block_bytes_;
  const char* name_;
  std::vector<std::unique_ptr<DekoBuffer>> blocks_;
  size_t current_ = 0;    // the block pieces come from
  uint64_t position_ = 0;  // in it
  uint64_t used_ = 0;
};

// The frame's uploads, recorded as they are asked for into a list of their own that runs ahead of the frame's.
class Uploader {
 public:
  Uploader(DkDevice device, DkQueue queue, MemoryPools& pools);

  // The GPU has finished the slot's last frame.
  void Begin();
  void Upload(const TextureRegion& to, std::span<const uint8_t> data);
  void Upload(const DekoBuffer& to, uint64_t offset, std::span<const uint8_t> data);
  // The list to submit ahead of the frame's: the uploads, the descriptors made since the last submit, and the barrier
  // that shows both, and `new_code`, to everything after it. Null when there is nothing.
  DkCmdList Finish(DescriptorSets& descriptors, bool new_code);

 private:
  // `data` copied where the GPU reads it, the list made ready for a copy from there.
  LinearMemory::Piece Stage(std::span<const uint8_t> data);
  // The uploads so far run and waited for, so their staging memory can be used again.
  void Flush();

  DkQueue queue_;
  CommandRecorder recorder_;
  LinearMemory staging_;
  bool copies_ = false;
};

// The timestamps a frame may write (CommandList::WriteTimestamp), and the bytes the GPU writes for each: the counter's
// value, then the time.
constexpr uint32_t kTimestampCapacity = 32;
constexpr uint32_t kTimestampBytes = 16;

// One frame in flight.
struct FrameSlot {
  FrameSlot(DkDevice device, DkQueue queue, MemoryPools& pools);

  CommandRecorder commands;
  LinearMemory transient;  // CommandList::Allocate and the uniforms pushed
  Uploader uploads;
  Memory timestamps;  // empty when it could not be had
  uint32_t timestamps_written = 0;
  DkFence done{};      // passes when the GPU has finished the frame
  DkFence acquired{};  // passes when the display has let the frame's swapchain image go
  uint64_t frame = 0;  // the last frame recorded in it, counted from 1
};

}  // namespace detip::native::render::rhi::deko3d

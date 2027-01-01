#pragma once

// The GPU buffers of geometry built once (docs/native_renderer.md 3.3 and decision 12): a model's meshes (its repacked
// vertices and its index lists) and, later, the sky's and the weather's meshes. A buffer is made from its bytes on any
// thread and named by its BufferId at once; the render thread creates and fills it with the next frame it records,
// before the frame's records run, and drops it again when it is released. A record naming a buffer that is not there
// (released, or never made) skips its draw.

#include <atomic>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::models {

// What a buffer is read as: vertices (and storage: the blend shapes' deltas, the fur physics prepass' input), indices
// (and storage: the fur physics prepass reads its triangle list), or vertices compute work writes (the fur's simulated
// tips, model_fur_physics.h).
enum class BufferUse : uint8_t { kVertex, kIndex, kComputeVertex };

class ModelBuffers {
 public:
  // Any thread: a buffer of these bytes, made with the next frame.
  BufferId Create(std::vector<uint8_t> bytes, BufferUse use, const char* name);
  // Any thread: the buffer let go with the next frame (the backend keeps it alive for the frames in flight that used it).
  void Release(BufferId buffer);
  // Any thread: a buffer made with Create given new bytes with the next frame, uploaded into it ahead of that frame's
  // commands (the frames before it drew what it held). A size other than the buffer's makes it again at the new size.
  // For geometry the CPU moves every tick (the membranes'), which would otherwise make and let go a buffer a tick.
  void Update(BufferId buffer, std::vector<uint8_t> bytes);

  // Render thread.
  void Attach(rhi::Device* device) { device_ = device; }
  void Detach();
  // The waiting creations and releases, in the order asked; the uploads recorded into `commands`. On a device with ray
  // queries, vertex and index buffers are made to be built into acceleration structures too.
  void Run(rhi::CommandList* commands);
  rhi::Buffer* Get(BufferId buffer) const;
  // Whether the buffer was ever given new bytes (Update): geometry the CPU moves, which a bottom level structure built
  // once would not follow.
  bool Updated(BufferId buffer) const { return updated_.contains(buffer.value); }

 private:
  struct Request {
    BufferId id;
    BufferUse use = BufferUse::kVertex;
    const char* name = "";
    std::vector<uint8_t> bytes;  // empty for a release
    bool release = false;
    bool update = false;  // new bytes for a buffer already made
  };

  rhi::Device* device_ = nullptr;
  std::atomic<uint32_t> next_{1};
  std::mutex mutex_;
  std::vector<Request> requests_;
  std::unordered_map<uint32_t, rhi::BufferPtr> buffers_;  // render thread only
  std::unordered_set<uint32_t> updated_;                  // render thread only
};

}  // namespace detip::native::render::models

#pragma once

// The device's graphics pipelines (rhi.h, Device::GetPipeline and RequestPipeline): one object per description, made on
// the thread that asks or by a pipeline worker, and the list of the pipelines a run made, kept between runs so the next
// run's workers make them before they are drawn (docs/native_rhi.md, pipeline workers).
//
// A driver compiles a pipeline's shaders for the GPU when it is made: a few milliseconds with the driver's own cache
// warm, up to a second or more when it is cold, all of it on the thread that makes it. The workers take that off the
// render thread wherever the backend can make pipelines on any thread (Device::makes_pipelines_on_any_thread).

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "render/rhi/rhi.h"

namespace detip::native::render::rhi {

// A description as a map's key.
struct PipelineDescKey {
  size_t operator()(const GraphicsPipelineDesc& desc) const { return size_t(HashOf(desc)); }
};

// A pipeline's description as the list keeps it: its shaders by name, the rest as it is.
struct PipelineListEntry {
  std::string vertex;
  std::string fragment;
  GraphicsPipelineDesc desc;  // its shaders null
};

// The list file: read (false when it is missing or of another layout) and written whole.
bool ReadPipelineList(const std::filesystem::path& file, std::vector<PipelineListEntry>& entries);
bool WritePipelineList(const std::filesystem::path& file, const std::vector<PipelineListEntry>& entries);

class PipelineCache {
 public:
  PipelineCache(Device& device, bool any_thread);
  ~PipelineCache();
  PipelineCache(const PipelineCache&) = delete;
  PipelineCache& operator=(const PipelineCache&) = delete;

  const GraphicsPipeline* Get(const GraphicsPipelineDesc& desc);
  // Waits as Get does unless `defer` (and the backend makes pipelines on any thread).
  const GraphicsPipeline* Request(const GraphicsPipelineDesc& desc, bool* pending, bool defer);
  // Handed to a worker to make, nothing waiting on it (the list's pipelines at the start).
  void Prewarm(const GraphicsPipelineDesc& desc);
  bool any_thread() const { return any_thread_; }

  // The time the asking threads spent making pipelines or waiting for a worker's, and how many they made, since the last
  // call (rhi.h, Device::TakePipelineWaits); and how many the workers made in all.
  void TakeWaits(double& ms, uint32_t& made_here);
  uint32_t made_by_workers() const { return made_by_workers_.load(std::memory_order_relaxed); }

  // The workers stopped (a pipeline being made is finished first; queued ones are dropped), then every pipeline made
  // handed to `release` and forgotten.
  template <typename Release>
  void Clear(Release release) {
    Stop();
    for (auto& [desc, slot] : slots_) {
      if (slot->pipeline) {
        release(slot->pipeline);
      }
    }
    slots_.clear();
    queue_.clear();
  }

  // Every pipeline made so far, for the list.
  std::vector<GraphicsPipelineDesc> Made();

 private:
  enum class State : uint8_t { kQueued, kMaking, kMade, kFailed };
  struct Slot {
    GraphicsPipelineDesc desc;
    GraphicsPipeline* pipeline = nullptr;
    State state = State::kQueued;
  };
  // Makes the slot's pipeline on this thread (its state already kMaking) and tells the waiters.
  GraphicsPipeline* MakeInto(Slot& slot);
  // With the lock held: the slot queued for a worker, the workers started at the first.
  void QueueLocked(Slot& slot);
  void WorkerLoop();
  void Stop();

  Device& device_;
  const bool any_thread_;
  std::mutex mutex_;
  std::condition_variable settled_;  // a slot made or failed
  std::condition_variable work_;     // a slot queued, or the workers stopping
  std::unordered_map<GraphicsPipelineDesc, std::unique_ptr<Slot>, PipelineDescKey> slots_;
  std::deque<Slot*> queue_;
  std::vector<std::thread> workers_;
  bool stopping_ = false;
  std::atomic<uint64_t> wait_ns_{0};
  std::atomic<uint32_t> made_here_{0};
  std::atomic<uint32_t> made_by_workers_{0};
};

}  // namespace detip::native::render::rhi

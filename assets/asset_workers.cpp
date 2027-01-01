// The asset workers (asset_workers.h): one queue per class under one lock, and the threads that serve them.

#include "assets/asset_workers.h"

#include <algorithm>
#include <array>
#include <condition_variable>
#include <format>
#include <list>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "platform/platform_thread.h"

namespace detip::native::assets {

namespace {

constexpr uint32_t kMinimumWorkers = 1;
constexpr uint32_t kMaximumWorkers = 6;
constexpr uint32_t kThreadsLeftFree = 2;  // the game thread and the render thread

constexpr size_t kClasses = static_cast<size_t>(WorkClass::kCount);

struct Queued {
  WorkClass workClass;
  std::list<uint64_t>::iterator at;
};

struct Workers {
  std::mutex mutex;
  std::condition_variable signal;
  std::array<std::list<uint64_t>, kClasses> queues;
  std::unordered_map<uint64_t, Queued> queued;
  std::vector<std::unique_ptr<platform::Thread>> threads;
  WorkFn work = nullptr;
  bool stopping = false;
};

Workers& State() {
  static Workers workers;
  return workers;
}

// The next aid to build, the soonest class first; false once the pool is stopping.
bool Next(Workers& workers, uint64_t* aid) {
  std::unique_lock lock(workers.mutex);
  for (;;) {
    if (workers.stopping) {
      return false;
    }
    for (std::list<uint64_t>& queue : workers.queues) {
      if (!queue.empty()) {
        *aid = queue.front();
        queue.pop_front();
        workers.queued.erase(*aid);
        return true;
      }
    }
    workers.signal.wait(lock);
  }
}

void Run() {
  Workers& workers = State();
  uint64_t aid = 0;
  while (Next(workers, &aid)) {
    workers.work(aid);
  }
}

}  // namespace

void WorkersStart(uint32_t count, WorkFn work) {
  Workers& workers = State();
  workers.work = work;
  workers.stopping = false;
  for (uint32_t i = 0; i < count; ++i) {
    workers.threads.push_back(std::make_unique<platform::Thread>(std::format("asset worker {}", i), platform::ThreadPriority::kLow, Run));
  }
}

void WorkersStop() {
  Workers& workers = State();
  {
    std::lock_guard lock(workers.mutex);
    workers.stopping = true;
    for (std::list<uint64_t>& queue : workers.queues) {
      queue.clear();
    }
    workers.queued.clear();
  }
  workers.signal.notify_all();
  workers.threads.clear();  // each Thread joins as it goes
}

uint32_t WorkersCount() {
  return static_cast<uint32_t>(State().threads.size());
}

uint32_t WorkersDefaultCount() {
  const uint32_t cpus = platform::CpuCount();
  return std::clamp(cpus > kThreadsLeftFree ? cpus - kThreadsLeftFree : 0u, kMinimumWorkers, kMaximumWorkers);
}

bool WorkersPush(uint64_t aid, WorkClass workClass) {
  Workers& workers = State();
  if (workers.threads.empty()) {
    return false;
  }
  {
    std::lock_guard lock(workers.mutex);
    std::list<uint64_t>& queue = workers.queues[static_cast<size_t>(workClass)];
    if (const auto found = workers.queued.find(aid); found != workers.queued.end()) {
      if (found->second.workClass <= workClass) {
        return true;
      }
      workers.queues[static_cast<size_t>(found->second.workClass)].erase(found->second.at);
      found->second = Queued{workClass, queue.insert(queue.end(), aid)};
      return true;
    }
    workers.queued.emplace(aid, Queued{workClass, queue.insert(queue.end(), aid)});
  }
  workers.signal.notify_one();
  return true;
}

bool WorkersTake(uint64_t aid) {
  Workers& workers = State();
  std::lock_guard lock(workers.mutex);
  const auto found = workers.queued.find(aid);
  if (found == workers.queued.end()) {
    return false;
  }
  workers.queues[static_cast<size_t>(found->second.workClass)].erase(found->second.at);
  workers.queued.erase(found);
  return true;
}

}  // namespace detip::native::assets

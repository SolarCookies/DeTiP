#pragma once

// The install's workers: a fixed number of threads at below normal priority, taking jobs in the order they come. The
// one thread that reads the source submits; Submit waits while the jobs not yet finished hold more than the byte
// budget, so the reader never runs far ahead of the workers and memory stays bounded.

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace detip::install {

class WorkQueue {
 public:
  WorkQueue(unsigned threads, uint64_t byte_budget);
  ~WorkQueue();
  WorkQueue(const WorkQueue&) = delete;
  WorkQueue& operator=(const WorkQueue&) = delete;

  // Queues `job`, which holds `bytes` until it has run.
  void Submit(std::function<void()> job, uint64_t bytes);
  // Waits until every job submitted has run.
  void Wait();

 private:
  struct Job {
    std::function<void()> run;
    uint64_t bytes = 0;
  };

  void Worker();

  std::vector<std::thread> threads_;
  std::mutex mutex_;
  std::condition_variable work_;
  std::condition_variable room_;
  std::deque<Job> jobs_;
  uint64_t byte_budget_ = 0;
  uint64_t bytes_held_ = 0;
  uint32_t running_ = 0;
  bool stop_ = false;
};

// Moves the whole process, and so every thread it makes, to below normal priority.
void LowerProcessPriority();

}  // namespace detip::install

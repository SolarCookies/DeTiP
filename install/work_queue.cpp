#include "install/work_queue.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace detip::install {

WorkQueue::WorkQueue(unsigned threads, uint64_t byte_budget) : byte_budget_(byte_budget) {
  for (unsigned i = 0; i < threads; ++i) {
    threads_.emplace_back([this] { Worker(); });
  }
}

WorkQueue::~WorkQueue() {
  {
    std::lock_guard lock(mutex_);
    stop_ = true;
  }
  work_.notify_all();
  for (std::thread& thread : threads_) thread.join();
}

void WorkQueue::Submit(std::function<void()> job, uint64_t bytes) {
  std::unique_lock lock(mutex_);
  // A job larger than the whole budget still goes in once the queue is empty.
  room_.wait(lock, [&] { return bytes_held_ == 0 || bytes_held_ + bytes <= byte_budget_; });
  bytes_held_ += bytes;
  jobs_.push_back({std::move(job), bytes});
  lock.unlock();
  work_.notify_one();
}

void WorkQueue::Wait() {
  std::unique_lock lock(mutex_);
  room_.wait(lock, [&] { return jobs_.empty() && running_ == 0; });
}

void WorkQueue::Worker() {
  for (;;) {
    Job job;
    {
      std::unique_lock lock(mutex_);
      work_.wait(lock, [&] { return stop_ || !jobs_.empty(); });
      if (jobs_.empty()) return;
      job = std::move(jobs_.front());
      jobs_.pop_front();
      ++running_;
    }
    job.run();
    {
      std::lock_guard lock(mutex_);
      --running_;
      bytes_held_ -= job.bytes;
    }
    room_.notify_all();
  }
}

void LowerProcessPriority() {
#if defined(_WIN32)
  SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
#endif
}

}  // namespace detip::install

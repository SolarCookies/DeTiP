// replay writer, native only: the thread a recording's files are written on (replay_writer.h).

#include "game/replay/replay_writer.h"

#include <utility>

#include "core/profile.h"
#include "platform/platform_thread.h"

namespace detip::native::replay::detail {

RecordingWriter::~RecordingWriter() {
  Stop();
}

void RecordingWriter::Post(std::function<void()> job) {
  std::lock_guard lock(mutex_);
  jobs_.push_back(std::move(job));
  if (!thread_.joinable()) {
    stopping_ = false;
    thread_ = std::thread([this] { Run(); });
  }
  wake_.notify_one();
}

void RecordingWriter::Drain() {
  std::unique_lock lock(mutex_);
  idle_.wait(lock, [this] { return jobs_.empty() && !running_; });
}

void RecordingWriter::Stop() {
  {
    std::lock_guard lock(mutex_);
    if (!thread_.joinable()) {
      return;
    }
    stopping_ = true;
  }
  wake_.notify_one();
  thread_.join();
  thread_ = std::thread();
}

void RecordingWriter::Run() {
  platform::SetCurrentThreadName("recording writer");
  std::unique_lock lock(mutex_);
  for (;;) {
    wake_.wait(lock, [this] { return !jobs_.empty() || stopping_; });
    if (jobs_.empty()) {
      return;  // stopping, every job run
    }
    std::function<void()> job = std::move(jobs_.front());
    jobs_.pop_front();
    running_ = true;
    lock.unlock();
    {
      DETIP_ZONE("recording write");
      job();
    }
    lock.lock();
    running_ = false;
    if (jobs_.empty()) {
      idle_.notify_all();
    }
  }
}

}  // namespace detip::native::replay::detail

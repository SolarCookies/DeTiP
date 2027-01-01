#pragma once

// replay writer, native only: the thread a recording's files are written on (replay_main.cpp, docs/native_replay.md).
//
// A recording writes its frames file every 600 frames and, at each checkpoint, the checkpoint's info, the segment's
// json and the playthrough's index. Each of those writes waits for the disk to have the bytes (FlushFileBuffers, so a
// power cut keeps them), which on a busy disk took 0.4 to 2 s of the main thread at a checkpoint
// (docs/native_profiling.md 11). The writer runs them one after another on a thread of its own, in the order they were
// posted, so the files go out as they did and the main thread only queues them.

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace detip::native::replay::detail {

class RecordingWriter {
 public:
  RecordingWriter() = default;
  ~RecordingWriter();
  RecordingWriter(const RecordingWriter&) = delete;
  RecordingWriter& operator=(const RecordingWriter&) = delete;

  // A job run on the writer's thread after every job posted before it; the thread starts with the first.
  void Post(std::function<void()> job);
  // Waits until every job posted so far has run.
  void Drain();
  // Drains, then ends the thread.
  void Stop();

 private:
  void Run();

  std::thread thread_;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::condition_variable idle_;
  std::deque<std::function<void()>> jobs_;
  bool running_ = false;  // a job is being run
  bool stopping_ = false;
};

}  // namespace detip::native::replay::detail

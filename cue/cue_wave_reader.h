#pragma once

// The waves of the in memory wave banks, read ahead on a thread of their own. A bank holds up to 159 files and fwaudio
// loads one whenever a cue needs it (again after 15 s unused), so reading them all where the bank loads held the game
// for up to a second. A bank is loaded at once instead, its waves follow on the thread, and a wave wanted before the
// thread has come to it is read by whoever wants it. What the game sees is the same either way: a wave is there when it
// is asked for.

#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <utility>

#include "platform/platform_audio.h"
#include "platform/platform_thread.h"

namespace detip::native::cue {

// One wave of a loaded bank, read once by the first thread that asks for it. Any thread.
class BankWave {
 public:
  explicit BankWave(std::filesystem::path file) : file_(std::move(file)) {}

  // The wave's sound, waiting for the read when another thread is at it. Null (logged) for a file that does not read.
  const platform::audio::SoundRef& Sound();

 private:
  const std::filesystem::path file_;
  std::once_flag read_;
  platform::audio::SoundRef sound_;
};

class WaveReader {
 public:
  WaveReader() = default;
  ~WaveReader();
  WaveReader(const WaveReader&) = delete;
  WaveReader& operator=(const WaveReader&) = delete;

  // The waves read in turn, after those already waiting (null ones passed over). One whose bank has gone by then is not
  // read.
  void ReadAhead(std::span<const std::shared_ptr<BankWave>> waves);

 private:
  void Run();

  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<std::weak_ptr<BankWave>> waiting_;
  bool stopping_ = false;
  platform::Thread thread_;  // started by the first bank
};

}  // namespace detip::native::cue

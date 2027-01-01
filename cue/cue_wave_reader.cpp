#include "cue/cue_wave_reader.h"

namespace detip::native::cue {

const platform::audio::SoundRef& BankWave::Sound() {
  std::call_once(read_, [this] { sound_ = platform::audio::Sound::FromWav(file_); });
  return sound_;
}

WaveReader::~WaveReader() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  changed_.notify_all();
  thread_.Join();
}

void WaveReader::ReadAhead(std::span<const std::shared_ptr<BankWave>> waves) {
  {
    std::lock_guard lock(mutex_);
    for (const std::shared_ptr<BankWave>& wave : waves) {
      if (wave) waiting_.push_back(wave);
    }
    if (!thread_.Joinable()) thread_ = platform::Thread("wave reader", platform::ThreadPriority::kNormal, [this] { Run(); });
  }
  changed_.notify_all();
}

void WaveReader::Run() {
  std::unique_lock lock(mutex_);
  for (;;) {
    changed_.wait(lock, [this] { return stopping_ || !waiting_.empty(); });
    if (stopping_) return;
    const std::weak_ptr<BankWave> next = std::move(waiting_.front());
    waiting_.pop_front();
    lock.unlock();
    if (const std::shared_ptr<BankWave> wave = next.lock()) wave->Sound();
    lock.lock();
  }
}

}  // namespace detip::native::cue

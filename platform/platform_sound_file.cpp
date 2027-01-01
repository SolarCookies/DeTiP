#include "platform/platform_sound_file.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>
#include <utility>

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

namespace detip::native::platform {

namespace {

std::string Utf8Path(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return {text.begin(), text.end()};
}

}  // namespace

// One file being played. The reader hands the whole of it to the stream, which plays it on SDL's thread.
struct SoundFilePlayer::Playback {
  std::filesystem::path file;
  std::mutex mutex;  // over the stream and the problem
  SDL_AudioStream* stream = nullptr;
  std::string problem;
  std::atomic<int> bytes = 0;  // 0 until it is read
  std::thread reader;

  Playback(std::filesystem::path path, float volume) : file(std::move(path)), reader([this, volume] { Read(volume); }) {}

  ~Playback() {
    reader.join();
    SDL_DestroyAudioStream(stream);
  }

  void Read(float volume) {
    SDL_AudioSpec spec;
    Uint8* samples = nullptr;
    Uint32 size = 0;
    SDL_AudioStream* opened = nullptr;
    const bool ready = SDL_InitSubSystem(SDL_INIT_AUDIO) && SDL_LoadWAV(Utf8Path(file).c_str(), &spec, &samples, &size) && (opened = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr)) != nullptr;
    const bool plays = ready && SDL_SetAudioStreamGain(opened, volume) && SDL_PutAudioStreamData(opened, samples, static_cast<int>(size)) && SDL_FlushAudioStream(opened) && SDL_ResumeAudioStreamDevice(opened);
    const std::lock_guard lock(mutex);
    stream = opened;
    if (plays) {
      bytes = static_cast<int>(size);
    } else {
      problem = SDL_GetError();
    }
    SDL_free(samples);
  }

  // The bytes still to play; none once it is over or never began.
  int Left() {
    const std::lock_guard lock(mutex);
    return stream != nullptr ? std::max(SDL_GetAudioStreamQueued(stream), 0) : 0;
  }
};

SoundFilePlayer::SoundFilePlayer() = default;
SoundFilePlayer::~SoundFilePlayer() = default;

void SoundFilePlayer::Play(const std::filesystem::path& file) {
  playback_.reset();
  playback_ = std::make_unique<Playback>(file, volume_);
}

void SoundFilePlayer::Stop() { playback_.reset(); }

void SoundFilePlayer::SetVolume(float volume) {
  volume_ = std::max(volume, 0.0f);
  if (playback_) {
    const std::lock_guard lock(playback_->mutex);
    if (playback_->stream != nullptr) {
      SDL_SetAudioStreamGain(playback_->stream, volume_);
    }
  }
}

std::filesystem::path SoundFilePlayer::Playing() {
  if (!playback_ || !Problem().empty() || (playback_->bytes != 0 && playback_->Left() == 0)) {
    return {};
  }
  return playback_->file;
}

float SoundFilePlayer::Position() {
  const int bytes = playback_ ? playback_->bytes.load() : 0;
  return bytes > 0 ? 1.0f - static_cast<float>(playback_->Left()) / static_cast<float>(bytes) : 0.0f;
}

std::string SoundFilePlayer::Problem() {
  if (!playback_) {
    return {};
  }
  const std::lock_guard lock(playback_->mutex);
  return playback_->problem;
}

}  // namespace detip::native::platform

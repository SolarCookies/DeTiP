#pragma once

// A sound file played by itself, one at a time, on a device stream of its own: what a tool lets one hear without the
// game's mixer (platform_audio.h), its volumes and its clock knowing of it. One thread asks; the file is read on another.

#include <filesystem>
#include <memory>
#include <string>

namespace detip::native::platform {

class SoundFilePlayer {
 public:
  SoundFilePlayer();
  ~SoundFilePlayer();
  SoundFilePlayer(const SoundFilePlayer&) = delete;
  SoundFilePlayer& operator=(const SoundFilePlayer&) = delete;

  // A wav file from its start, in place of what plays.
  void Play(const std::filesystem::path& file);
  void Stop();
  // 1 is as loud as the file is.
  void SetVolume(float volume);
  // The file that plays or is being read to be; empty once it is over.
  std::filesystem::path Playing();
  // How far it has come, 0 to 1.
  float Position();
  // Why the last file could not be played, empty when it could.
  std::string Problem();

 private:
  struct Playback;
  std::unique_ptr<Playback> playback_;
  float volume_ = 1.0f;
};

}  // namespace detip::native::platform

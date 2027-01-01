#pragma once

// The installed sound file: a RIFF WAVE of 16 bit PCM at the wave's own rate and channel count. A wave with a loop
// region also gets a sampler ("smpl") chunk with that one loop, so audio tools loop it the way the game does; the bank
// json carries the same values (docs/native_install.md 2.6).

#include <cstdint>
#include <span>
#include <vector>

namespace detip::install::audio {

struct WavLoop {
  uint32_t start = 0;   // in sample frames
  uint32_t length = 0;  // 0 for none
};

// The whole file's bytes for interleaved samples.
std::vector<uint8_t> MakeWav(std::span<const int16_t> samples, uint32_t channels, uint32_t rate, const WavLoop& loop);

}  // namespace detip::install::audio

#include "install/audio/wav_file.h"

#include <cstring>

namespace detip::install::audio {

namespace {

constexpr uint16_t kFormatPcm = 1;
constexpr uint16_t kBitsPerSample = 16;
constexpr uint32_t kFmtBytes = 16;
constexpr uint32_t kSmplBytes = 36 + 24;  // the sampler header, then one loop

void PutU32(std::vector<uint8_t>& out, uint32_t value) {
  for (int i = 0; i < 4; ++i) out.push_back(uint8_t(value >> (8 * i)));
}

void PutU16(std::vector<uint8_t>& out, uint16_t value) {
  out.push_back(uint8_t(value));
  out.push_back(uint8_t(value >> 8));
}

void PutTag(std::vector<uint8_t>& out, const char (&tag)[5]) { out.insert(out.end(), tag, tag + 4); }

}  // namespace

std::vector<uint8_t> MakeWav(std::span<const int16_t> samples, uint32_t channels, uint32_t rate, const WavLoop& loop) {
  const uint32_t data_bytes = uint32_t(samples.size() * sizeof(int16_t));
  const bool looped = loop.length > 0;
  const uint32_t riff_bytes = 4 + (8 + kFmtBytes) + (8 + data_bytes + (data_bytes & 1)) + (looped ? 8 + kSmplBytes : 0);
  std::vector<uint8_t> out;
  out.reserve(8 + riff_bytes);

  PutTag(out, "RIFF");
  PutU32(out, riff_bytes);
  PutTag(out, "WAVE");

  PutTag(out, "fmt ");
  PutU32(out, kFmtBytes);
  PutU16(out, kFormatPcm);
  PutU16(out, uint16_t(channels));
  PutU32(out, rate);
  PutU32(out, rate * channels * (kBitsPerSample / 8));
  PutU16(out, uint16_t(channels * (kBitsPerSample / 8)));
  PutU16(out, kBitsPerSample);

  PutTag(out, "data");
  PutU32(out, data_bytes);
  const size_t at = out.size();
  out.resize(at + data_bytes);
  for (size_t i = 0; i < samples.size(); ++i) {
    const uint16_t value = uint16_t(samples[i]);
    out[at + i * 2] = uint8_t(value);
    out[at + i * 2 + 1] = uint8_t(value >> 8);
  }
  if (data_bytes & 1) out.push_back(0);

  if (looped) {
    // The sampler chunk: manufacturer, product, sample period in ns, MIDI unity note and fraction, SMPTE format and
    // offset, one loop, no extra data; the loop is forward, its end the last frame played (inclusive).
    PutTag(out, "smpl");
    PutU32(out, kSmplBytes);
    PutU32(out, 0);
    PutU32(out, 0);
    PutU32(out, rate ? 1000000000u / rate : 0);
    PutU32(out, 60);
    PutU32(out, 0);
    PutU32(out, 0);
    PutU32(out, 0);
    PutU32(out, 1);
    PutU32(out, 0);
    PutU32(out, 0);
    PutU32(out, 0);
    PutU32(out, loop.start);
    PutU32(out, loop.start + loop.length - 1);
    PutU32(out, 0);
    PutU32(out, 0);
  }
  return out;
}

}  // namespace detip::install::audio

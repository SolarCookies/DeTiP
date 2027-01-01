#pragma once

// Reading the game's wave banks (docs/native_audio.md 1.9, docs/native_install.md 2.6): XACT wave banks of version 43,
// big endian ("DNBW"). The header holds five regions (offset and length at +12): the bank data (flags, entry count,
// name, sizes), the entry metadata (24 bytes an entry), the seek tables, an unused region and the wave data. An entry's
// metadata is its duration in samples (the first word shifted right by 4), its format word (tag in bits 0 and 1:
// 0 PCM, 1 XMA; channels in bits 2 to 4; rate in bits 5 to 22; block align in bits 23 to 30; bit 31 set for 16 bit
// PCM), where its data lies in the wave data region, and its loop region in samples.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace detip::install::audio {

enum class WaveFormat : uint8_t { kPcm = 0, kXma = 1, kAdpcm = 2, kWma = 3 };

struct WaveEntry {
  WaveFormat format = WaveFormat::kPcm;
  uint32_t channels = 0;
  uint32_t rate = 0;
  uint32_t block_align = 0;
  bool pcm16 = false;
  uint32_t samples = 0;      // the duration, in sample frames
  uint32_t data_offset = 0;  // in the file
  uint32_t data_bytes = 0;
  uint32_t loop_start = 0;   // in sample frames
  uint32_t loop_length = 0;  // 0 for no loop region
};

struct WaveBankFile {
  std::string name;
  uint32_t flags = 0;
  bool streaming = false;
  uint32_t alignment = 0;
  std::vector<WaveEntry> entries;
};

// Reads a wave bank's header and entries from its first bytes (`head` holds at least the header, the bank data and
// the metadata region; 64 KiB is plenty for the game's banks, ParseWaveBank says how much it needs otherwise).
std::optional<WaveBankFile> ParseWaveBank(std::span<const uint8_t> head, uint64_t file_size, std::string* why, uint64_t* bytes_needed = nullptr);

}  // namespace detip::install::audio

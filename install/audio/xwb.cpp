#include "install/audio/xwb.h"

#include <algorithm>
#include <cstring>

#include "install/asset_reader.h"

namespace detip::install::audio {

namespace {

constexpr char kMagic[4] = {'D', 'N', 'B', 'W'};
constexpr uint32_t kVersion = 43;
constexpr uint32_t kRegionCount = 5;
constexpr uint32_t kRegionBankData = 0;
constexpr uint32_t kRegionEntries = 1;
constexpr uint32_t kRegionWaveData = 4;
constexpr uint32_t kEntryBytes = 24;
constexpr uint32_t kFlagStreaming = 0x1;
constexpr size_t kNameBytes = 64;

void SetWhy(std::string* why, std::string text) {
  if (why) *why = std::move(text);
}

}  // namespace

std::optional<WaveBankFile> ParseWaveBank(std::span<const uint8_t> head, uint64_t file_size, std::string* why, uint64_t* bytes_needed) {
  const uint64_t header_bytes = 12 + kRegionCount * 8;
  if (head.size() < header_bytes || std::memcmp(head.data(), kMagic, 4) != 0) {
    SetWhy(why, "not a version 43 wave bank (no DNBW header)");
    return std::nullopt;
  }
  const uint8_t* p = head.data();
  if (LoadBigU32(p + 4) != kVersion) {
    SetWhy(why, "a wave bank of version " + std::to_string(LoadBigU32(p + 4)) + ", not 43");
    return std::nullopt;
  }
  uint32_t region_offset[kRegionCount];
  uint32_t region_length[kRegionCount];
  for (uint32_t r = 0; r < kRegionCount; ++r) {
    region_offset[r] = LoadBigU32(p + 12 + r * 8);
    region_length[r] = LoadBigU32(p + 16 + r * 8);
  }
  const uint64_t needed = std::max<uint64_t>(uint64_t(region_offset[kRegionBankData]) + region_length[kRegionBankData], uint64_t(region_offset[kRegionEntries]) + region_length[kRegionEntries]);
  if (bytes_needed) *bytes_needed = needed;
  if (head.size() < needed) {
    SetWhy(why, "the wave bank's header regions are past the bytes read");
    return std::nullopt;
  }

  const uint8_t* bank = p + region_offset[kRegionBankData];
  WaveBankFile file;
  file.flags = LoadBigU32(bank);
  file.streaming = (file.flags & kFlagStreaming) != 0;
  const uint32_t count = LoadBigU32(bank + 4);
  file.name = std::string(reinterpret_cast<const char*>(bank + 8), strnlen(reinterpret_cast<const char*>(bank + 8), kNameBytes));
  const uint32_t entry_bytes = LoadBigU32(bank + 72);
  file.alignment = LoadBigU32(bank + 80);
  if (entry_bytes != kEntryBytes || uint64_t(count) * entry_bytes > region_length[kRegionEntries]) {
    SetWhy(why, "the wave bank's entries are not 24 byte records within their region");
    return std::nullopt;
  }

  const uint32_t data_start = region_offset[kRegionWaveData];
  const uint32_t data_length = region_length[kRegionWaveData];
  file.entries.reserve(count);
  for (uint32_t e = 0; e < count; ++e) {
    const uint8_t* record = p + region_offset[kRegionEntries] + e * kEntryBytes;
    const uint32_t format = LoadBigU32(record + 4);
    WaveEntry entry;
    entry.samples = LoadBigU32(record) >> 4;
    entry.format = WaveFormat(format & 3);
    entry.channels = (format >> 2) & 7;
    entry.rate = (format >> 5) & 0x3FFFF;
    entry.block_align = (format >> 23) & 0xFF;
    entry.pcm16 = (format >> 31) != 0;
    const uint32_t play_offset = LoadBigU32(record + 8);
    entry.data_bytes = LoadBigU32(record + 12);
    entry.loop_start = LoadBigU32(record + 16);
    entry.loop_length = LoadBigU32(record + 20);
    entry.data_offset = data_start + play_offset;
    if (uint64_t(play_offset) + entry.data_bytes > data_length || uint64_t(entry.data_offset) + entry.data_bytes > file_size) {
      SetWhy(why, "entry " + std::to_string(e) + "'s data lies past the wave data region");
      return std::nullopt;
    }
    if (entry.channels == 0 || entry.rate == 0) {
      SetWhy(why, "entry " + std::to_string(e) + " has no channels or rate");
      return std::nullopt;
    }
    file.entries.push_back(entry);
  }
  return file;
}

}  // namespace detip::install::audio

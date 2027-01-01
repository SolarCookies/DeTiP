// xma_check: decodes every XMA wave of the game's wave banks with detip_native_xma and reports how they came out.
//
//   xma_check <the game's Beta folder> [<folder for the sample wavs>] [--threads <n>]
//
// Reads Beta/xwavebank/* and Beta/xwavebankloc/english/* (read only), parses each XWB (version 43, big endian: a
// header with five regions; the bank data in region 0, the 24 byte entry records in region 1, the wave data in region
// 4), decodes each XMA entry, and compares the frames decoded with the entry's own sample count. It writes a few
// decoded waves (a voice, a footstep, a stereo music entry, a four channel entry) as wav files for listening. It plays
// nothing.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "xma_decoder.h"

namespace {

namespace fs = std::filesystem;

uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

// One entry of a wave bank, as its 24 byte record says.
struct Entry {
  uint32_t index = 0;
  uint32_t samples = 0;  // flagsAndDuration >> 4
  uint32_t tag = 0;      // 0 PCM, 1 XMA, 2 ADPCM, 3 WMA
  uint32_t channels = 0;
  uint32_t rate = 0;
  uint32_t offset = 0;   // into the file
  uint32_t length = 0;
  uint32_t loop_start = 0;
  uint32_t loop_total = 0;
};

struct Bank {
  fs::path file;
  std::string name;
  bool streaming = false;
  std::vector<Entry> entries;
};

std::optional<Bank> ReadBank(const fs::path& file, std::string* why) {
  std::ifstream stream(file, std::ios::binary);
  std::vector<uint8_t> head(1 << 16);
  stream.read(reinterpret_cast<char*>(head.data()), std::streamsize(head.size()));
  head.resize(size_t(stream.gcount()));
  if (head.size() < 52 || std::string(head.begin(), head.begin() + 4) != "DNBW") {
    *why = "not a big endian XWB";
    return std::nullopt;
  }
  uint32_t region_offset[5];
  for (int r = 0; r < 5; ++r) region_offset[r] = Be32(&head[12 + 8 * r]);
  const uint8_t* bank = &head[region_offset[0]];
  Bank result;
  result.file = file;
  result.streaming = (Be32(bank) & 1) != 0;
  const uint32_t count = Be32(bank + 4);
  result.name = std::string(reinterpret_cast<const char*>(bank + 8), strnlen(reinterpret_cast<const char*>(bank + 8), 64));
  const uint32_t record = Be32(bank + 72);
  if (record != 24) {
    *why = "entry records of " + std::to_string(record) + " bytes";
    return std::nullopt;
  }
  std::vector<uint8_t> records(size_t(count) * record);
  stream.clear();
  stream.seekg(region_offset[1]);
  stream.read(reinterpret_cast<char*>(records.data()), std::streamsize(records.size()));
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t* p = &records[size_t(i) * record];
    const uint32_t format = Be32(p + 4);
    Entry entry;
    entry.index = i;
    entry.samples = Be32(p) >> 4;
    entry.tag = format & 3;
    entry.channels = (format >> 2) & 7;
    entry.rate = (format >> 5) & 0x3FFFF;
    entry.offset = region_offset[4] + Be32(p + 8);
    entry.length = Be32(p + 12);
    entry.loop_start = Be32(p + 16);
    entry.loop_total = Be32(p + 20);
    result.entries.push_back(entry);
  }
  return result;
}

std::vector<uint8_t> ReadRange(const fs::path& file, uint32_t offset, uint32_t length) {
  std::ifstream stream(file, std::ios::binary);
  std::vector<uint8_t> bytes(length);
  stream.seekg(offset);
  stream.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(length));
  bytes.resize(size_t(stream.gcount()));
  return bytes;
}

void WriteWav(const fs::path& file, const int16_t* pcm, size_t frames, int channels, uint32_t rate) {
  std::ofstream out(file, std::ios::binary);
  auto u32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
  auto u16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
  const uint32_t data_bytes = uint32_t(frames * size_t(channels) * 2);
  out.write("RIFF", 4);
  u32(36 + data_bytes);
  out.write("WAVEfmt ", 8);
  u32(16);
  u16(1);
  u16(uint16_t(channels));
  u32(rate);
  u32(rate * uint32_t(channels) * 2);
  u16(uint16_t(channels * 2));
  u16(16);
  out.write("data", 4);
  u32(data_bytes);
  out.write(reinterpret_cast<const char*>(pcm), std::streamsize(data_bytes));
}

// What one bank's decode found.
struct BankReport {
  uint32_t xma = 0;
  uint32_t other = 0;
  uint32_t decoded = 0;
  uint32_t failed = 0;
  uint32_t equal = 0;
  uint64_t frames = 0;
  uint64_t clipped = 0;
  double seconds = 0;
  int peak = 0;
  double sum_squares = 0;
  uint64_t samples = 0;
  std::map<long long, uint32_t> extra;   // decoded frames minus the entry's count, how often
  std::map<long long, uint32_t> leading; // near silent frames at the start (|x| < 64), in 64 frame steps
};

// The sample waves to write: which bank file and entry.
struct Sample {
  std::string what;
  fs::path bank;
  uint32_t entry = 0;
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: xma_check <Beta folder> [<sample wav folder>] [--threads <n>]\n");
    return 1;
  }
  const fs::path beta = argv[1];
  fs::path samples_folder;
  unsigned threads = 2;
  for (int i = 2; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--threads" && i + 1 < argc) threads = unsigned(std::max(1, std::atoi(argv[++i])));
    else samples_folder = arg;
  }

  std::vector<fs::path> files;
  for (const fs::path folder : {beta / "xwavebank", beta / "xwavebankloc" / "english"}) {
    std::error_code error;
    for (const auto& item : fs::directory_iterator(folder, error)) {
      if (item.is_regular_file()) files.push_back(item.path());
    }
  }
  std::sort(files.begin(), files.end());

  std::vector<Bank> banks;
  for (const fs::path& file : files) {
    std::string why;
    std::optional<Bank> bank = ReadBank(file, &why);
    if (!bank) {
      std::printf("skipped %s: %s\n", file.filename().string().c_str(), why.c_str());
      continue;
    }
    banks.push_back(std::move(*bank));
  }

  // The sample waves: the first speech entry, an entry of a bank named for footsteps, the first stereo entry and the
  // first four channel entry.
  std::vector<Sample> wanted;
  for (const Bank& bank : banks) {
    for (const Entry& entry : bank.entries) {
      if (entry.tag != 1) continue;
      auto want = [&](const char* what) {
        if (std::none_of(wanted.begin(), wanted.end(), [&](const Sample& s) { return s.what == what; })) wanted.push_back({what, bank.file, entry.index});
      };
      if (bank.file.parent_path().filename() == "english") want("voice");
      if (bank.name.find("fstp") != std::string::npos || bank.name.find("footstep") != std::string::npos) want("footstep");
      if (entry.channels == 2 && entry.samples > 44100 * 20) want("music_stereo");
      if (entry.channels == 4) want("four_channel");
    }
  }

  std::vector<BankReport> reports(banks.size());
  std::atomic<size_t> next{0};
  std::mutex print_mutex;
  const auto start = std::chrono::steady_clock::now();
  auto worker = [&]() {
    for (size_t b = next++; b < banks.size(); b = next++) {
      const Bank& bank = banks[b];
      BankReport& report = reports[b];
      const auto bank_start = std::chrono::steady_clock::now();
      for (const Entry& entry : bank.entries) {
        if (entry.tag != 1) {
          ++report.other;
          continue;
        }
        ++report.xma;
        const std::vector<uint8_t> data = ReadRange(bank.file, entry.offset, entry.length);
        int16_t* pcm = nullptr;
        size_t frames = 0;
        const int result = detip_xma_decode(data.data(), data.size(), int(entry.channels), int(entry.rate), &pcm, &frames);
        if (result < 0) {
          ++report.failed;
          std::lock_guard lock(print_mutex);
          std::printf("  FAILED %s entry %u: error %d\n", bank.name.c_str(), entry.index, result);
          continue;
        }
        ++report.decoded;
        report.frames += frames;
        const long long extra = (long long)frames - (long long)entry.samples;
        ++report.extra[extra];
        if (extra == 0) ++report.equal;
        size_t lead = 0;
        while (lead < frames && std::abs(pcm[lead * entry.channels]) < 64) ++lead;
        ++report.leading[(long long)(lead / 64) * 64];
        for (size_t i = 0; i < frames * entry.channels; ++i) {
          const int v = pcm[i];
          if (v >= 32767 || v <= -32768) ++report.clipped;
          report.peak = std::max(report.peak, std::abs(v));
          report.sum_squares += double(v) * double(v);
        }
        report.samples += frames * entry.channels;
        for (const Sample& sample : wanted) {
          if (!samples_folder.empty() && sample.bank == bank.file && sample.entry == entry.index) {
            std::error_code error;
            fs::create_directories(samples_folder, error);
            const fs::path out = samples_folder / (sample.what + "_" + bank.name + "_" + std::to_string(entry.index) + ".wav");
            WriteWav(out, pcm, frames, int(entry.channels), entry.rate);
          }
        }
        detip_xma_free(pcm);
      }
      report.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - bank_start).count();
      std::lock_guard lock(print_mutex);
      std::printf("%-28s %4u xma %u other, %u failed, %u of %u equal to the count, peak %d, %.2f s\n", bank.name.c_str(), report.xma, report.other, report.failed, report.equal, report.decoded, report.peak, report.seconds);
      std::fflush(stdout);
    }
  };
  std::vector<std::thread> pool;
  for (unsigned t = 0; t < threads; ++t) pool.emplace_back(worker);
  for (std::thread& t : pool) t.join();
  const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

  BankReport total;
  double audio_seconds = 0;
  for (size_t b = 0; b < banks.size(); ++b) {
    const BankReport& r = reports[b];
    total.xma += r.xma;
    total.other += r.other;
    total.decoded += r.decoded;
    total.failed += r.failed;
    total.equal += r.equal;
    total.frames += r.frames;
    total.clipped += r.clipped;
    total.peak = std::max(total.peak, r.peak);
    total.sum_squares += r.sum_squares;
    total.samples += r.samples;
    for (const auto& [k, v] : r.extra) total.extra[k] += v;
    for (const auto& [k, v] : r.leading) total.leading[k] += v;
    for (const Entry& e : banks[b].entries) {
      if (e.tag == 1 && e.rate) audio_seconds += double(e.samples) / e.rate;
    }
  }
  std::printf("\nTotal: %zu banks, %u XMA entries (%u other), %u decoded, %u failed\n", banks.size(), total.xma, total.other, total.decoded, total.failed);
  std::printf("Frames decoded equal to the entry's count: %u of %u\n", total.equal, total.decoded);
  std::printf("Decoded minus count, how often:\n");
  for (const auto& [k, v] : total.extra) std::printf("  %+lld: %u\n", k, v);
  std::printf("Near silent frames at the start (first channel, |x| < 64), in steps of 64:\n");
  for (const auto& [k, v] : total.leading) {
    if (k <= 2048) std::printf("  %lld..%lld: %u\n", k, k + 63, v);
  }
  std::printf("Clipped samples: %llu of %llu; peak %d; RMS %.1f\n", (unsigned long long)total.clipped, (unsigned long long)total.samples, total.peak, total.samples ? std::sqrt(total.sum_squares / double(total.samples)) : 0.0);
  std::printf("Audio: %.2f hours in %.1f s on %u threads (%.0fx real time)\n", audio_seconds / 3600.0, wall, threads, audio_seconds / std::max(wall, 1e-9));
  return total.failed ? 2 : 0;
}

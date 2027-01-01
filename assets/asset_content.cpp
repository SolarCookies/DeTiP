// Content bytes (asset_content.h): every installed file a loader reads, through the cache's level 1.

#include "assets/asset_content.h"

#include <algorithm>
#include <system_error>
#include <unordered_map>

#include "assets/asset_cache.h"
#include "assets/asset_stats.h"
#include "platform/platform_files.h"
#include "platform/platform_time.h"

namespace detip::native::assets {

namespace {

// The files only in memory, by path. Written before the game starts and read from then on, so it needs no lock.
std::unordered_map<std::string, ContentBytes>& Provided() {
  static std::unordered_map<std::string, ContentBytes> provided;
  return provided;
}

// The installed files listed ahead, by path. Written by the reading ahead alone until `ready`, and never after.
struct Listed {
  std::unordered_map<std::string, FileStamp> files;
  std::atomic<bool> ready = false;

  bool Has(const std::string& key) const { return ready.load(std::memory_order_acquire) && files.contains(key); }
};

Listed& TheListed() {
  static Listed listed;
  return listed;
}

std::atomic<ContentReadNote>& ReadNote() {
  static std::atomic<ContentReadNote> note = nullptr;
  return note;
}

// A file read from the disk, kept by the cache and told to whoever notes them.
void Keep(const std::string& key, const ContentBytes& bytes) {
  TheCache().KeepContent(key, bytes);
  if (const ContentReadNote note = ReadNote().load(std::memory_order_acquire); note != nullptr) {
    note(key, bytes);
  }
}

// How much of a file is read at once ahead, so the end of the program waits for no more than this.
constexpr size_t kReadAheadStep = 256 * 1024;

}  // namespace

void ContentProvide(const std::filesystem::path& file, ContentBytes bytes) {
  Provided()[file.generic_string()] = std::move(bytes);
}

bool ContentExists(const std::filesystem::path& file) {
  const std::string key = file.generic_string();
  return Provided().contains(key) || TheCache().HasContent(key) || TheListed().Has(key) || platform::Exists(file);
}

ContentBytes ContentRead(const std::filesystem::path& file, std::string* problem) {
  const platform::Ticks start = platform::Now();
  const std::string key = file.generic_string();
  if (const auto provided = Provided().find(key); provided != Provided().end()) {
    StatsNoteRead(provided->second.Size(), platform::Now() - start, false);
    return provided->second;
  }
  if (ContentBytes kept = TheCache().FindContent(key)) {
    StatsNoteRead(kept.Size(), platform::Now() - start, false);
    return kept;
  }
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(file, bytes)) {
    *problem = "cannot open " + file.string();
    return {};
  }
  ContentBytes read(std::move(bytes));
  StatsNoteRead(read.Size(), platform::Now() - start, true);
  Keep(key, read);
  return read;
}

void ContentList(const std::filesystem::path& content, const std::atomic<bool>& stop) {
  Listed& listed = TheListed();
  if (listed.ready) {
    return;
  }
  std::error_code error;
  for (std::filesystem::recursive_directory_iterator entry(content, error); !error && entry != std::filesystem::recursive_directory_iterator(); entry.increment(error)) {
    if (stop) {
      return;
    }
    std::error_code unknown;
    if (entry->is_regular_file(unknown)) {
      const FileStamp stamp = {.size = entry->file_size(unknown), .time = static_cast<int64_t>(entry->last_write_time(unknown).time_since_epoch().count())};
      listed.files.insert_or_assign(entry->path().generic_string(), stamp);
    }
  }
  listed.ready.store(true, std::memory_order_release);
}

std::optional<FileStamp> ContentStamp(const std::string& key) {
  const Listed& listed = TheListed();
  if (!listed.ready.load(std::memory_order_acquire)) {
    return std::nullopt;
  }
  const auto found = listed.files.find(key);
  return found != listed.files.end() ? std::optional(found->second) : std::nullopt;
}

void ContentNoteReads(ContentReadNote note) {
  ReadNote().store(note, std::memory_order_release);
}

uint64_t ContentReadAhead(const std::filesystem::path& file, const std::atomic<bool>& stop) {
  const std::string key = file.generic_string();
  if (!TheCache().KeepsBuilt() || Provided().contains(key) || TheCache().HasContent(key)) {
    return 0;
  }
  platform::File source = platform::File::Open(file, platform::FileMode::kRead);
  const int64_t size = source ? source.Size() : -1;
  if (size <= 0) {
    return 0;
  }
  std::vector<uint8_t> bytes(static_cast<size_t>(size));
  for (size_t done = 0; done < bytes.size();) {
    const size_t read = stop ? 0 : source.Read(bytes.data() + done, std::min(kReadAheadStep, bytes.size() - done));
    if (read == 0) {
      return 0;
    }
    done += read;
  }
  Keep(key, ContentBytes(std::move(bytes)));
  return static_cast<uint64_t>(size);
}

}  // namespace detip::native::assets

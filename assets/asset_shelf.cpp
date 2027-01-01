// The shelf (asset_shelf.h): one file with the small installed files the game has read.
//
// The file is kMark, then an entry a file: an EntryHead, the file's path from the content folder on, and its bytes. Entries are
// only ever added at the end. One that a stopped program left unfinished does not match its hash, and is where reading ends.

#include "assets/asset_shelf.h"

#include <xxhash.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

#include "assets/asset_cache.h"
#include "assets/asset_content.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "platform/platform_time.h"

namespace detip::native::assets {

namespace {

constexpr std::string_view kMark = "DeTiP shelf 0001";
constexpr double kMiB = 1024.0 * 1024.0;

// A larger file is read quickly enough from its own place.
constexpr uint64_t kLargestFile = 2 * 1024 * 1024;

// How much of the shelf is read at once.
constexpr size_t kBlock = 8 * 1024 * 1024;

struct EntryHead {
  uint64_t hash = 0;  // of all that follows it: the rest of the head, the path and the bytes
  FileStamp stamp;
  uint64_t path = 0;  // the path's length; the bytes' is the stamp's size
};
static_assert(sizeof(EntryHead) == 32 && offsetof(EntryHead, stamp) == sizeof(EntryHead::hash));

struct Entry {
  std::string path;
  FileStamp stamp;
  ContentBytes bytes;
};

struct Shelf {
  std::filesystem::path file;
  std::filesystem::path content;
  std::string root;  // the content folder's path and its slash, which an installed file's starts with
  uint64_t limit = 0;
  std::unique_ptr<platform::Thread> thread;  // reads the shelf
  std::atomic<bool> stopping = false;
  std::atomic<bool> taken = false;           // the shelf was read to its end

  // Who writes the shelf's alone, once it is taken.
  std::mutex writing;
  uint64_t size = 0;                        // the bytes on the shelf that are of use
  bool anew = false;                        // it is to be written from its start: there is none, or it holds too much of no use
  std::vector<Entry> kept;                  // what it held that is of use, to be written again when it is written anew
  std::unordered_set<std::string> shelved;  // the paths of what is on it

  std::mutex noting;
  std::vector<std::pair<std::string, ContentBytes>> noted;  // the files read from the disk since, by their path (generic_string)
  uint64_t noted_size = 0;
};

Shelf& TheShelf() {
  static Shelf shelf;
  return shelf;
}

uint64_t HashOf(std::span<const uint8_t> entry) {
  return XXH3_64bits(entry.data() + sizeof(EntryHead::hash), entry.size() - sizeof(EntryHead::hash));
}

void Append(std::vector<uint8_t>& file, const Entry& entry) {
  const size_t start = file.size();
  const EntryHead head = {.stamp = entry.stamp, .path = entry.path.size()};
  const std::span<const uint8_t> bytes = entry.bytes.Bytes();
  file.resize(start + sizeof(head) + entry.path.size() + bytes.size());
  uint8_t* const at = file.data() + start;
  std::memcpy(at, &head, sizeof(head));
  std::memcpy(at + sizeof(head), entry.path.data(), entry.path.size());
  std::memcpy(at + sizeof(head) + entry.path.size(), bytes.data(), bytes.size());
  const uint64_t hash = HashOf(std::span(file).subspan(start));
  std::memcpy(at, &hash, sizeof(hash));
}

// The entry `rest` begins with, taken off it; none at the end, or at an entry that is not whole.
struct Shelved {
  std::string_view path;
  FileStamp stamp;
  std::span<const uint8_t> bytes;
};
std::optional<Shelved> TakeEntry(std::span<const uint8_t>& rest) {
  EntryHead head;
  if (rest.size() < sizeof(head)) {
    return std::nullopt;
  }
  std::memcpy(&head, rest.data(), sizeof(head));
  const uint64_t left = rest.size() - sizeof(head);
  if (head.path > left || head.stamp.size > left - head.path) {
    return std::nullopt;
  }
  const std::span<const uint8_t> entry = rest.first(static_cast<size_t>(sizeof(head) + head.path + head.stamp.size));
  if (HashOf(entry) != head.hash) {
    return std::nullopt;
  }
  rest = rest.subspan(entry.size());
  const std::span<const uint8_t> path = entry.subspan(sizeof(head), static_cast<size_t>(head.path));
  return Shelved{{reinterpret_cast<const char*>(path.data()), path.size()}, head.stamp, entry.subspan(sizeof(head) + path.size())};
}

// A file read from the disk, noted for the shelf.
void Note(const std::string& key, const ContentBytes& bytes) {
  Shelf& shelf = TheShelf();
  if (bytes.Size() == 0 || bytes.Size() > kLargestFile || !key.starts_with(shelf.root)) {
    return;
  }
  const std::lock_guard lock(shelf.noting);
  if (shelf.noted_size + bytes.Size() <= shelf.limit) {
    shelf.noted_size += bytes.Size();
    shelf.noted.emplace_back(key, bytes);
  }
}

// Takes an entry into the cache's bytes. False when it is of no use: its file is another one by now, or there twice.
bool Take(Shelf& shelf, const Shelved& entry) {
  std::string path(entry.path);
  const std::string key = shelf.root + path;
  if (ContentStamp(key) != entry.stamp || shelf.size + entry.bytes.size() > shelf.limit || !shelf.shelved.insert(path).second) {
    return false;
  }
  ContentBytes bytes(std::vector<uint8_t>(entry.bytes.begin(), entry.bytes.end()));
  TheCache().KeepContent(key, bytes);
  shelf.size += bytes.Size();
  shelf.kept.push_back({std::move(path), entry.stamp, std::move(bytes)});
  return true;
}

// The thread: the installed files listed, then the shelf read from its start to its end, each file in the cache as soon as it
// is read. The shelf is in the order the files were first wanted in, so those of the start come first.
void TakeAll(Shelf& shelf) {
  const platform::Ticks start = platform::Now();
  ContentList(shelf.content, shelf.stopping);
  uint64_t useless = 0;
  bool whole = false;
  std::vector<uint8_t> block(kMark.size());
  platform::File file = platform::File::Open(shelf.file, platform::FileMode::kRead);
  if (file && file.Read(block.data(), block.size()) == block.size() && std::memcmp(block.data(), kMark.data(), kMark.size()) == 0) {
    block.clear();
    for (bool more = true; more && !shelf.stopping;) {
      const size_t left = block.size();
      block.resize(left + kBlock);
      const size_t read = file.Read(block.data() + left, kBlock);
      block.resize(left + read);
      std::span<const uint8_t> rest(block);
      while (const std::optional<Shelved> entry = TakeEntry(rest)) {
        useless += Take(shelf, *entry) ? 0 : entry->bytes.size();
      }
      whole = rest.empty();
      more = read != 0 && rest.size() < kBlock;  // an entry is far smaller than a block: with more left over it is not whole
      block.erase(block.begin(), block.end() - static_cast<ptrdiff_t>(rest.size()));
    }
  }
  if (shelf.stopping) {
    return;
  }
  platform::LogInfo("assets: the shelf {}: {} files, {:.1f} MB, in {:.2f} s", shelf.file.string(), shelf.kept.size(), static_cast<double>(shelf.size) / kMiB, platform::TicksToSeconds(platform::Now() - start));
  shelf.anew = !whole || useless > shelf.size / 4;
  if (!shelf.anew) {
    shelf.kept.clear();
  }
  shelf.taken.store(true, std::memory_order_release);
}

}  // namespace

std::filesystem::path ShelfFile(const std::filesystem::path& content) {
  std::filesystem::path file = content;
  file += ".shelf";
  return file;
}

void ShelfOpen(const std::filesystem::path& content, uint64_t limit) {
  Shelf& shelf = TheShelf();
  shelf.file = ShelfFile(content);
  shelf.content = content;
  shelf.root = content.generic_string() + "/";
  shelf.limit = limit;
  shelf.stopping = false;
  shelf.taken = false;
  shelf.size = 0;
  shelf.shelved.clear();
  ContentNoteReads(Note);
  shelf.thread = std::make_unique<platform::Thread>("shelf", platform::ThreadPriority::kNormal, [&shelf] { TakeAll(shelf); });
}

void ShelfWait(const std::atomic<bool>& stop) {
  constexpr std::chrono::milliseconds kLook{10};
  const Shelf& shelf = TheShelf();
  while (shelf.thread != nullptr && !shelf.taken.load(std::memory_order_acquire) && !stop) {
    std::this_thread::sleep_for(kLook);
  }
}

void ShelfWrite() {
  Shelf& shelf = TheShelf();
  if (!shelf.taken.load(std::memory_order_acquire)) {
    return;
  }
  const std::lock_guard one_writer(shelf.writing);
  std::vector<std::pair<std::string, ContentBytes>> noted;
  {
    const std::lock_guard lock(shelf.noting);
    noted.swap(shelf.noted);
    shelf.noted_size = 0;
  }
  std::vector<Entry> entries = std::exchange(shelf.kept, {});
  for (auto& [key, bytes] : noted) {
    // The stamp is the one the file was listed with. A file that changed before it was read does not match its own the next
    // time, and is read again.
    const std::optional<FileStamp> stamp = ContentStamp(key);
    std::string path = key.substr(shelf.root.size());
    if (stamp && stamp->size == bytes.Size() && shelf.size + bytes.Size() <= shelf.limit && shelf.shelved.insert(path).second) {
      shelf.size += bytes.Size();
      entries.push_back({std::move(path), *stamp, std::move(bytes)});
    }
  }
  if (entries.empty()) {
    return;
  }
  const bool anew = std::exchange(shelf.anew, false);
  std::vector<uint8_t> file;
  if (anew) {
    file.assign(kMark.begin(), kMark.end());
  }
  for (const Entry& entry : entries) {
    Append(file, entry);
  }
  bool written = false;
  if (anew) {
    written = platform::WriteWholeFile(shelf.file, file);
  } else if (platform::File end = platform::File::Open(shelf.file, platform::FileMode::kAppend)) {
    written = end.Write(file.data(), file.size()) == file.size();
  }
  if (written) {
    platform::LogInfo("assets: {} files put on the shelf, {:.1f} MB", entries.size(), static_cast<double>(file.size()) / kMiB);
  } else {
    // An install that cannot be written to, or a shelf another copy of the game has open: the files stay in their own places.
    platform::LogInfo("assets: the shelf {} cannot be written", shelf.file.string());
    ContentNoteReads(nullptr);
  }
}

void ShelfClose() {
  Shelf& shelf = TheShelf();
  if (shelf.thread == nullptr) {
    return;
  }
  shelf.stopping = true;
  shelf.thread.reset();  // joins
  ShelfWrite();
  ContentNoteReads(nullptr);
  shelf.noted.clear();
  shelf.noted_size = 0;
  shelf.kept.clear();
}

}  // namespace detip::native::assets

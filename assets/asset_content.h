#pragma once

// Content bytes (docs/native_assets.md 3.3, level 1): the one way the asset loaders read an installed file. A read
// gives the whole file as shared, immutable bytes. When the cache keeps a file's bytes (asset_cache.h: with Streamed
// Assets off, up to its budget; on, a small window), the next read of that file takes them from memory instead of the
// disk, so loading the asset again is parse only. The bytes are a pure input of the loaders, so where they came from
// never changes what a loader builds.
//
// A loader reads its own file through its request (LoadRequest::Read, loader.h) and any other file it needs (a
// cutscene's animations, textures.csv) with ContentRead. Any thread.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::assets {

// An installed file's bytes, shared by every reader and by the cache. Empty when the file could not be read.
class ContentBytes {
 public:
  ContentBytes() = default;
  explicit ContentBytes(std::vector<uint8_t> bytes) : block_(std::make_shared<const std::vector<uint8_t>>(std::move(bytes))) {}

  explicit operator bool() const { return block_ != nullptr; }
  std::span<const uint8_t> Bytes() const { return block_ != nullptr ? std::span<const uint8_t>(*block_) : std::span<const uint8_t>(); }
  std::string_view Text() const { return block_ != nullptr ? std::string_view(reinterpret_cast<const char*>(block_->data()), block_->size()) : std::string_view(); }
  size_t Size() const { return block_ != nullptr ? block_->size() : 0; }
  // The bytes themselves, for a layer that knows nothing of this one (the renderer).
  std::shared_ptr<const std::vector<uint8_t>> Shared() const { return block_; }

 private:
  std::shared_ptr<const std::vector<uint8_t>> block_;
};

// The bytes of an installed file: the cache's when it keeps them, else read from the disk (and offered to the cache).
// Empty with *problem set ("cannot open <file>") when the file cannot be read.
ContentBytes ContentRead(const std::filesystem::path& file, std::string* problem);

// A file that is only in memory (asset_made.h): from here on ContentRead gives these bytes for that path. Before anything
// is read on another thread.
void ContentProvide(const std::filesystem::path& file, ContentBytes bytes);
// Whether ContentRead can read the file: provided, kept by the cache, among the files listed ahead, or on the disk.
bool ContentExists(const std::filesystem::path& file);

// Reading ahead (asset_read_ahead.h, asset_shelf.h). Both give up when `stop` is set.
//
// Lists the installed files, once, so ContentExists need not ask the disk for them. By one thread at a time.
void ContentList(const std::filesystem::path& content, const std::atomic<bool>& stop);
// A file's bytes brought into the cache for a later ContentRead: how many came from the disk, 0 when they are there
// already, when the cache keeps no files for long (Streamed Assets on) or when the file could not be read (whoever
// wants it says so). Not counted among the game's reads.
uint64_t ContentReadAhead(const std::filesystem::path& file, const std::atomic<bool>& stop);

// What tells that an installed file is the same one: its size and when it was last written, in the system's own count.
struct FileStamp {
  uint64_t size = 0;
  int64_t time = 0;
  bool operator==(const FileStamp&) const = default;
};
// The stamp of a file as it was listed (ContentList), by its path (generic_string). None for one that was not.
std::optional<FileStamp> ContentStamp(const std::string& key);

// Told of every file read from the disk, on the thread that read it: its path (generic_string) and its bytes. Null for nobody.
using ContentReadNote = void (*)(const std::string& key, const ContentBytes& bytes);
void ContentNoteReads(ContentReadNote note);

}  // namespace detip::native::assets

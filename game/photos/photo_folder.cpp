// photo_folder, native only: the pictures folder, as files. See photo_folder.h.

#include "game/photos/photo_folder.h"

#include <algorithm>
#include <format>
#include <map>
#include <mutex>
#include <system_error>
#include <utility>

#include "install/png.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::photos {

namespace {

constexpr uint64_t kMaxFileBytes = 64ull << 20;  // no photo is near this
constexpr uint32_t kMaxChunkBytes = 4u << 20;    // nor any photo's crates near this

std::filesystem::path PicturesFolder() {
  return platform::SaveRoot() / "pictures";
}

// The path, or the first of "name (2).png", "name (3).png" and so on that no file has.
std::filesystem::path FreePath(const std::filesystem::path& wanted) {
  std::filesystem::path path = wanted;
  for (uint32_t number = 2; platform::Exists(path); ++number) {
    path = wanted;
    path.replace_filename(wanted.stem().concat(std::format(" ({})", number)).concat(wanted.extension().native()));
  }
  return path;
}

bool IsPng(const std::filesystem::path& path) {
  std::string extension = TextOf(path.extension());
  for (char& c : extension) {
    c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  }
  return extension == ".png";
}

// The crates' chunk read without the rest of the file.
std::optional<std::vector<uint8_t>> ReadChunk(const std::filesystem::path& path) {
  platform::File file = platform::File::Open(path, platform::FileMode::kRead);
  const int64_t size = file ? file.Size() : -1;
  if (size <= 0) {
    return std::nullopt;
  }
  const auto read = [&file](uint64_t at, std::span<uint8_t> into) { return file.Seek(static_cast<int64_t>(at), platform::SeekFrom::kStart) >= 0 && file.Read(into.data(), into.size()) == into.size(); };
  return install::ReadPngChunk(read, static_cast<uint64_t>(size), kCratesChunk, kMaxChunkBytes);
}

// The folder's list of its own photos: a line for each, the album's content name, a tab and the file's name.
class Folder {
 public:
  std::mutex mutex;
  std::filesystem::path last;  // the photo saved last, until the album has named it

  std::map<std::string, std::string>& Album() {
    if (!loaded_) {
      loaded_ = true;
      std::vector<uint8_t> bytes;
      platform::ReadWholeFile(ListPath(), bytes);
      const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
      for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        const std::string_view line = text.substr(at, end - at);
        if (const size_t tab = line.find('\t'); tab != std::string_view::npos) {
          album_.insert_or_assign(std::string(line.substr(0, tab)), std::string(line.substr(tab + 1)));
        }
        at = end + 1;
      }
    }
    return album_;
  }

  void SaveAlbum() {
    std::string text;
    for (const auto& [content, name] : album_) {
      text += std::format("{}\t{}\n", content, name);
    }
    if (!platform::WriteWholeFile(ListPath(), std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()))) {
      platform::LogWarn("photos: {} could not be written", TextOf(ListPath()));
    }
  }

  std::filesystem::path PathOfAlbum(const std::string& content) {
    const auto found = Album().find(content);
    return found != Album().end() ? PicturesFolder() / PathOf(found->second) : std::filesystem::path();
  }

 private:
  static std::filesystem::path ListPath() { return PicturesFolder() / "album.txt"; }

  std::map<std::string, std::string> album_;
  bool loaded_ = false;
};

Folder& TheFolder() {
  static Folder folder;
  return folder;
}

}  // namespace

std::filesystem::path PathOf(std::string_view utf8) {
  return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string TextOf(const std::filesystem::path& path) {
  const std::u8string text = path.generic_u8string();
  return std::string(text.begin(), text.end());
}

bool FolderSave(const std::string& name, std::span<const uint8_t> file) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  folder.last = FreePath(PicturesFolder() / PathOf(name));
  if (platform::WriteWholeFile(folder.last, file)) {
    return true;
  }
  folder.last.clear();
  return false;
}

bool FolderNameLast(const std::string& content) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  if (folder.last.empty()) {
    return false;
  }
  folder.Album().insert_or_assign(content, TextOf(folder.last.filename()));
  folder.SaveAlbum();
  return ReadChunk(folder.last).has_value();
}

bool FolderAdd(const std::string& content, PhotoCrate crate) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  const std::filesystem::path path = folder.PathOfAlbum(content);
  std::vector<uint8_t> file;
  if (path.empty() || !platform::ReadWholeFile(path, file)) {
    return false;
  }
  const std::optional<std::span<const uint8_t>> chunk = install::FindPngChunk(file, kCratesChunk);
  std::vector<PhotoCrate> crates = chunk ? ReadCrates(*chunk).value_or(std::vector<PhotoCrate>()) : std::vector<PhotoCrate>();
  crates.insert(crates.begin(), std::move(crate));
  const std::vector<uint8_t> written = install::WithPngChunk(file, {kCratesChunk, WriteCrates(crates)});
  return !written.empty() && platform::WriteWholeFile(path, written);
}

void FolderDelete(const std::filesystem::path& path) {
  const std::filesystem::path deleted = PicturesFolder() / "deleted";
  if (platform::CreateDirectories(deleted) && platform::RenameFile(path, FreePath(deleted / path.filename()))) {
    platform::LogInfo("photos: {} is in the deleted pictures", TextOf(path.filename()));
  } else {
    platform::LogWarn("photos: {} could not be moved to the deleted pictures", TextOf(path.filename()));
  }
}

void FolderDelete(const std::string& content) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  const std::filesystem::path path = folder.PathOfAlbum(content);
  if (path.empty()) {
    return;
  }
  folder.Album().erase(content);
  folder.SaveAlbum();
  if (platform::Exists(path)) {
    FolderDelete(path);
  }
}

std::filesystem::path FolderPathOf(const std::string& content) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  return folder.PathOfAlbum(content);
}

std::vector<std::string> FolderAlbum() {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  std::vector<std::string> contents;
  for (const auto& [content, name] : folder.Album()) {
    contents.push_back(content);
  }
  return contents;
}

std::vector<FolderPicture> FolderLook(const std::vector<std::string>& album) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  std::map<std::string, std::string> contents;  // by file name
  for (const auto& [content, name] : folder.Album()) {
    if (std::ranges::find(album, content) != album.end()) {
      contents.emplace(name, content);
    }
  }
  std::vector<FolderPicture> pictures;
  for (const platform::DirectoryEntry& entry : platform::EnumerateDirectory(PicturesFolder())) {
    const std::filesystem::path path = PicturesFolder() / PathOf(entry.name);
    const auto known = contents.find(entry.name);
    const bool unnamed = known == contents.end() && path == folder.last;  // the album is still saving it
    if (entry.directory || entry.size > kMaxFileBytes || unnamed || !IsPng(path)) {
      continue;
    }
    pictures.push_back({path, known != contents.end() ? known->second : std::string(), ReadChunk(path).has_value()});
  }
  return pictures;
}

std::vector<uint8_t> ReadPicture(const std::filesystem::path& path) {
  std::vector<uint8_t> file;
  const int64_t size = platform::FileSize(path);
  if (!IsPng(path) || size <= 0 || static_cast<uint64_t>(size) > kMaxFileBytes || !platform::ReadWholeFile(path, file)) {
    return {};
  }
  return file;
}

std::optional<std::vector<PhotoCrate>> ReadPictureCrates(const std::filesystem::path& path) {
  const std::optional<std::vector<uint8_t>> chunk = ReadChunk(path);
  std::optional<std::vector<PhotoCrate>> crates = chunk ? ReadCrates(*chunk) : std::nullopt;
  if (!crates || crates->empty()) {
    platform::LogInfo("photos: {} has nothing in it{}", TextOf(path.filename()), chunk ? " that can be read" : "");
    return std::nullopt;
  }
  return crates;
}

std::string FolderKeep(const std::filesystem::path& from, std::span<const uint8_t> file) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  for (const platform::DirectoryEntry& entry : platform::EnumerateDirectory(PicturesFolder())) {
    std::vector<uint8_t> other;
    if (!entry.directory && entry.size == file.size() && platform::ReadWholeFile(PicturesFolder() / PathOf(entry.name), other) && std::ranges::equal(other, file)) {
      return entry.name;
    }
  }
  const std::filesystem::path path = FreePath(PicturesFolder() / from.filename());
  if (!platform::WriteWholeFile(path, file)) {
    platform::LogWarn("photos: {} could not be copied to the pictures folder", TextOf(path.filename()));
    return {};
  }
  platform::LogInfo("photos: {} is in the pictures folder", TextOf(path.filename()));
  return TextOf(path.filename());
}

void FolderUnpacked(const std::string& name, const std::vector<PhotoCrate>& left) {
  Folder& folder = TheFolder();
  std::lock_guard lock(folder.mutex);
  const std::filesystem::path path = PicturesFolder() / PathOf(name);
  if (left.empty()) {
    if (platform::RemoveFile(path)) {
      platform::LogInfo("photos: {} is unpacked and deleted", name);
    } else {
      platform::LogWarn("photos: {} is unpacked, but could not be deleted", name);
    }
    return;
  }
  std::vector<uint8_t> file;
  const std::vector<uint8_t> written = platform::ReadWholeFile(path, file) ? install::WithPngChunk(file, {kCratesChunk, WriteCrates(left)}) : std::vector<uint8_t>();
  if (!written.empty() && platform::WriteWholeFile(path, written)) {
    platform::LogInfo("photos: {} crates are left in {}", left.size(), name);
  } else {
    platform::LogWarn("photos: what is left in {} could not be written", name);
  }
}

}  // namespace detip::native::photos

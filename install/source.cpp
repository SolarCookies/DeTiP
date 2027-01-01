#include "install/source.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include <utility>

#include "install/image_file.h"
#include "install/xdvdfs.h"

namespace detip::install {

namespace {

namespace fs = std::filesystem;

std::string Lower(std::string_view text) {
  std::string lower(text);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return lower;
}

// A disc image, read in place. One file handle, so reads take turns.
class ImageSource final : public Source {
 public:
  bool Open(std::shared_ptr<ImageFile> file, const fs::path& path, std::string* why) {
    path_ = path;
    switch (image_.Open(std::move(file))) {
      case xdvdfs::OpenResult::kCannotOpen:
        *why = "could not open '" + path.string() + "'";
        return false;
      case xdvdfs::OpenResult::kNotAnImage:
        *why = "'" + path.string() + "' is not an Xbox 360 disc image (no XDVDFS volume found)";
        return false;
      case xdvdfs::OpenResult::kOpened:
        break;
    }
    std::vector<xdvdfs::Entry> entries;
    if (!image_.List(entries, why)) return false;
    for (const xdvdfs::Entry& entry : entries) {
      if (!entry.directory) files_[Lower(entry.path)] = {entry.sector, entry.size};
    }
    return true;
  }

  std::string Kind() const override { return "image"; }
  fs::path Path() const override { return path_; }

  std::optional<uint64_t> Size(std::string_view path) override {
    const auto found = files_.find(Lower(path));
    if (found == files_.end()) return std::nullopt;
    return found->second.size;
  }

  bool Read(std::string_view path, uint64_t offset, void* buffer, size_t size) override {
    const auto found = files_.find(Lower(path));
    if (found == files_.end() || offset > found->second.size || size > found->second.size - offset) return false;
    std::lock_guard lock(mutex_);
    return image_.ReadAt(uint64_t(found->second.sector) * xdvdfs::kSectorSize + offset, buffer, size);
  }

 private:
  struct File {
    uint32_t sector = 0;
    uint32_t size = 0;
  };

  fs::path path_;
  xdvdfs::Image image_;
  std::unordered_map<std::string, File> files_;
  std::mutex mutex_;
};

// A folder of extracted files: `root` holds Beta/. The file read last stays open, so reading the pack caff by caff doesn't open
// it again every time. Only that one: the sounds alone are 200 files, and a Mac lets a program have 256 open.
class FolderSource final : public Source {
 public:
  explicit FolderSource(fs::path root) : root_(std::move(root)) {}

  std::string Kind() const override { return "folder"; }
  fs::path Path() const override { return root_; }

  std::optional<uint64_t> Size(std::string_view path) override {
    std::error_code error;
    const uint64_t size = fs::file_size(Resolve(path), error);
    if (error) return std::nullopt;
    return size;
  }

  bool Read(std::string_view path, uint64_t offset, void* buffer, size_t size) override {
    std::lock_guard lock(mutex_);
    if (!OpenStream(path)) return false;
    stream_.clear();
    stream_.seekg(std::streamoff(offset), std::ios::beg);
    stream_.read(static_cast<char*>(buffer), std::streamsize(size));
    return bool(stream_) && size_t(stream_.gcount()) == size;
  }

 private:
  fs::path Resolve(std::string_view path) const { return root_ / xdvdfs::Utf8ToPath(std::string(path)); }

  // Makes `path` the open file; false when it can't be opened.
  bool OpenStream(std::string_view path) {
    std::string name = Lower(path);
    if (!stream_.is_open() || name != stream_name_) {
      stream_ = std::ifstream(Resolve(path), std::ios::binary);
      stream_name_ = std::move(name);
    }
    return stream_.is_open();
  }

  fs::path root_;
  std::ifstream stream_;
  std::string stream_name_;  // lower case
  std::mutex mutex_;
};

}  // namespace

std::unique_ptr<Source> Source::Open(const fs::path& path, std::string* why) {
  std::error_code error;
  if (fs::is_directory(path, error)) {
    if (fs::is_directory(path / "Beta" / "packed", error)) return std::make_unique<FolderSource>(path);
    if (fs::is_directory(path / "packed", error) && Lower(path.filename().string()) == "beta") return std::make_unique<FolderSource>(path.parent_path());
    *why = "'" + path.string() + "' holds no Beta/packed folder: give the game's folder (the one with default.xex and Beta) or a disc image";
    return nullptr;
  }
  if (!fs::is_regular_file(path, error)) {
    *why = "'" + path.string() + "' is neither a folder nor a file";
    return nullptr;
  }
  return Open(OpenImageFile(path), path, why);
}

std::unique_ptr<Source> Source::Open(std::shared_ptr<ImageFile> image, const fs::path& name, std::string* why) {
  auto source = std::make_unique<ImageSource>();
  if (!source->Open(std::move(image), name, why)) return nullptr;
  return source;
}

std::optional<std::vector<uint8_t>> Source::ReadAll(std::string_view path) {
  const std::optional<uint64_t> size = Size(path);
  if (!size) return std::nullopt;
  std::vector<uint8_t> bytes(static_cast<size_t>(*size));
  if (!bytes.empty() && !Read(path, 0, bytes.data(), bytes.size())) return std::nullopt;
  return bytes;
}

}  // namespace detip::install

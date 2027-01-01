#pragma once

// Where the game's files are read from (docs/native_install.md 1): a disc image, read in place through the XDVDFS reader
// (xdvdfs.h), or a folder of files extracted before. Either way a file is named by its path from the disc's root,
// '/' between names ("Beta/packed/db_index.bin"), matched ignoring case as the disc's file system does.

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace detip::install {

class ImageFile;  // image_file.h

class Source {
 public:
  virtual ~Source() = default;

  // Opens `path`: a disc image file, or a folder holding Beta/ (or Beta/ itself). Null, with `why`, for anything else.
  static std::unique_ptr<Source> Open(const std::filesystem::path& path, std::string* why);

  // The disc image a program opened itself, `name` for the messages.
  static std::unique_ptr<Source> Open(std::shared_ptr<ImageFile> image, const std::filesystem::path& name, std::string* why);

  // "image" or "folder", and what was opened.
  virtual std::string Kind() const = 0;
  virtual std::filesystem::path Path() const = 0;

  // A file's size; none when the source has no such file.
  virtual std::optional<uint64_t> Size(std::string_view path) = 0;
  // Reads `size` bytes at `offset` of a file; false when it is missing or shorter. Any thread.
  virtual bool Read(std::string_view path, uint64_t offset, void* buffer, size_t size) = 0;

  // A whole file; none when it is missing or can't be read.
  std::optional<std::vector<uint8_t>> ReadAll(std::string_view path);
};

}  // namespace detip::install

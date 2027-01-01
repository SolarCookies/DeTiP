#pragma once

// The bytes of a disc image, wherever they are. The installer opens one by its path (OpenImageFile); a program whose player chose a
// file that has no path, as Android's file picker gives, reads it its own way and hands it over (Options::image, install.h).

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace detip::install {

class ImageFile {
 public:
  virtual ~ImageFile() = default;
  virtual uint64_t Size() const = 0;
  // Reads `size` bytes at `offset`; false past the end or on an error. One thread at a time.
  virtual bool Read(uint64_t offset, void* buffer, size_t size) = 0;
};

// An image on a disk. One cut into parts named .001, .002 and so on, as a FAT32 card needs that holds no file above 4 GB, is given
// by its first part. Null when it cannot be opened.
std::unique_ptr<ImageFile> OpenImageFile(const std::filesystem::path& path);

}  // namespace detip::install

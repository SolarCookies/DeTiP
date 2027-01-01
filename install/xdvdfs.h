#pragma once

// Reading an Xbox 360 disc image's file system (XDVDFS) in place, for the installer's image source (source.cpp):
//
//   xdvdfs::Image image;
//   if (image.Open(OpenImageFile("game.iso")) != xdvdfs::OpenResult::kOpened) ...
//   std::vector<xdvdfs::Entry> entries;
//   image.List(entries, &why);
//   image.ReadAt(uint64_t(entry.sector) * xdvdfs::kSectorSize + offset, buffer, size);
//
// The image is a plain XDVDFS image, or a whole disc dump (XGD1, XGD2, XGD3) with the game partition somewhere after
// the video one; offsets given to ReadAt are from the start of the game partition. One Image is one file handle: use
// it from one thread at a time.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "install/image_file.h"

namespace detip::install::xdvdfs {

inline constexpr uint32_t kSectorSize = 2048;

// One file or folder of the image.
struct Entry {
  std::string path;     // from the root, '/' between names, UTF-8 ("Beta/packed/db_index.bin")
  uint32_t sector = 0;  // where its bytes start (a folder: its directory table)
  uint32_t size = 0;
  bool directory = false;
};

enum class OpenResult {
  kOpened,
  kCannotOpen,   // the file could not be opened
  kNotAnImage,   // no XDVDFS volume at any of the known partition offsets
};

class Image {
 public:
  // Takes the image (null for one that could not be opened) and finds its game partition.
  OpenResult Open(std::shared_ptr<ImageFile> file);

  // Every file and folder below the root, each folder before what it holds. False, with `why`, for a damaged image.
  bool List(std::vector<Entry>& out, std::string* why);

  // Reads `size` bytes at `offset` from the start of the game partition; false past the end of the file.
  bool ReadAt(uint64_t offset, void* buffer, size_t size);

 private:
  bool CollectTree(uint32_t table_sector, uint32_t table_size, const std::string& path, int depth, std::vector<Entry>& out, std::vector<uint64_t>& visited, std::string* why);

  std::shared_ptr<ImageFile> file_;
  uint64_t length_ = 0;
  uint64_t base_ = 0;
  uint32_t root_sector_ = 0;
  uint32_t root_size_ = 0;
};

// A UTF-8 string as a path, without the system code page getting in the way.
std::filesystem::path Utf8ToPath(const std::string& utf8);

}  // namespace detip::install::xdvdfs

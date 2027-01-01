#include "install/xdvdfs.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace detip::install::xdvdfs {

namespace {

namespace fs = std::filesystem;

constexpr size_t kDirentHeaderSize = 0xe;
constexpr uint64_t kVolumeSector = 32;
constexpr uint8_t kAttrDirectory = 0x10;

// Where the game partition starts: a plain XDVDFS image, then XGD1, XGD2 and XGD3 disc dumps.
constexpr uint64_t kPartitionOffsets[] = {0, 405798912, 265879552, 34078720};

constexpr char kVolumeMagic[20] = {'M', 'I', 'C', 'R', 'O', 'S', 'O', 'F', 'T', '*', 'X', 'B', 'O', 'X', '*', 'M', 'E', 'D', 'I', 'A'};

// Limits that keep a damaged image from sending the walk round in circles or through all of memory.
constexpr uint32_t kMaxDirentTableSectors = 4096;
constexpr int kMaxDirectoryDepth = 64;

uint32_t Read32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }

// Windows-1252's 0x80..0x9F, which names on the disc use; 0 where it has nothing.
constexpr uint16_t kCp1252High[32] = {
    0x20AC, 0x0000, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x0000, 0x017D, 0x0000,
    0x0000, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x0000, 0x017E, 0x0178,
};

// Windows-1252 bytes, as names on the disc are written, to UTF-8.
std::string Cp1252ToUtf8(const uint8_t* bytes, size_t length) {
  std::string out;
  out.reserve(length);
  for (size_t i = 0; i < length; i++) {
    uint32_t cp = bytes[i];
    if (cp >= 0x80 && cp <= 0x9f) {
      cp = kCp1252High[cp - 0x80];
      if (cp == 0) cp = 0xfffd;
    }
    if (cp < 0x80) {
      out.push_back(char(cp));
    } else if (cp < 0x800) {
      out.push_back(char(0xc0 | (cp >> 6)));
      out.push_back(char(0x80 | (cp & 0x3f)));
    } else {
      out.push_back(char(0xe0 | (cp >> 12)));
      out.push_back(char(0x80 | ((cp >> 6) & 0x3f)));
      out.push_back(char(0x80 | (cp & 0x3f)));
    }
  }
  return out;
}

// A name no file system would refuse and that stays inside its folder; anything else marks the image as damaged.
bool IsSafeName(const std::string& name) {
  if (name.empty() || name == "." || name == ".." || name.size() > 255) return false;
  for (unsigned char c : name) {
    if (c < 0x20) return false;
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
  }
  return true;
}

void SetWhy(std::string* why, const char* text) {
  if (why) *why = text;
}

}  // namespace

fs::path Utf8ToPath(const std::string& utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }

OpenResult Image::Open(std::shared_ptr<ImageFile> file) {
  if (!file) return OpenResult::kCannotOpen;
  file_ = std::move(file);
  length_ = file_->Size();

  for (uint64_t base : kPartitionOffsets) {
    if (base >= length_) continue;
    base_ = base;
    uint8_t sector[kSectorSize];
    if (!ReadAt(kVolumeSector * kSectorSize, sector, sizeof(sector))) continue;
    if (std::memcmp(sector, kVolumeMagic, sizeof(kVolumeMagic)) != 0) continue;
    if (std::memcmp(sector + 0x7ec, kVolumeMagic, sizeof(kVolumeMagic)) != 0) continue;
    root_sector_ = Read32(sector + 0x14);
    root_size_ = Read32(sector + 0x18);
    return OpenResult::kOpened;
  }
  base_ = 0;
  return OpenResult::kNotAnImage;
}

bool Image::ReadAt(uint64_t offset, void* buffer, size_t size) {
  return file_->Read(base_ + offset, buffer, size);
}

bool Image::List(std::vector<Entry>& out, std::string* why) {
  out.clear();
  std::vector<uint64_t> visited;
  return CollectTree(root_sector_, root_size_, std::string(), 0, out, visited, why);
}

// A directory's entries. Each is a 14 byte header and a name, padded to 4 bytes; none crosses a sector, and a run of
// 0x00 or 0xFF fills the rest of one.
bool Image::CollectTree(uint32_t table_sector, uint32_t table_size, const std::string& path, int depth, std::vector<Entry>& out, std::vector<uint64_t>& visited, std::string* why) {
  if (depth > kMaxDirectoryDepth) {
    SetWhy(why, "The image directory tree is nested too deeply.");
    return false;
  }
  if (table_size == 0) return true;
  const uint64_t key = (uint64_t(table_sector) << 32) | table_size;
  if (std::find(visited.begin(), visited.end(), key) != visited.end()) return true;
  visited.push_back(key);

  const uint32_t sector_count = (table_size + kSectorSize - 1) / kSectorSize;
  if (sector_count > kMaxDirentTableSectors) {
    SetWhy(why, "The image contains a malformed directory table.");
    return false;
  }
  std::vector<uint8_t> buffer(size_t(sector_count) * kSectorSize);
  if (!ReadAt(uint64_t(table_sector) * kSectorSize, buffer.data(), buffer.size())) {
    SetWhy(why, "The image ended unexpectedly while reading a directory table. It may be truncated or corrupt.");
    return false;
  }

  std::vector<Entry> entries;
  size_t sector = 0;
  size_t offset = 0;
  while (sector < sector_count) {
    if (offset + kDirentHeaderSize > kSectorSize) {
      sector++;
      offset = 0;
      continue;
    }
    const uint8_t* dirent = buffer.data() + sector * kSectorSize + offset;
    bool all_zero = true, all_ones = true;
    for (size_t i = 0; i < kDirentHeaderSize; i++) {
      if (dirent[i] != 0x00) all_zero = false;
      if (dirent[i] != 0xff) all_ones = false;
    }
    if (all_zero || all_ones) {
      sector++;
      offset = 0;
      continue;
    }

    Entry entry;
    entry.sector = Read32(dirent + 4);
    entry.size = Read32(dirent + 8);
    entry.directory = (dirent[12] & kAttrDirectory) != 0;
    const uint8_t name_length = dirent[13];
    if (offset + kDirentHeaderSize + name_length > kSectorSize) {
      SetWhy(why, "The image contains a malformed directory entry.");
      return false;
    }
    const std::string name = Cp1252ToUtf8(dirent + kDirentHeaderSize, name_length);
    if (!IsSafeName(name)) {
      SetWhy(why, "The image contains a file name that cannot be written to disk.");
      return false;
    }
    entry.path = path.empty() ? name : path + "/" + name;
    entries.push_back(std::move(entry));

    offset += kDirentHeaderSize + name_length;
    offset = (offset + 3) & ~size_t(3);
  }

  for (const Entry& entry : entries) {
    if (!entry.directory && entry.size != 0 && uint64_t(entry.sector) * kSectorSize + entry.size > length_) {
      if (why) *why = "The image is truncated: '" + entry.path + "' extends past the end of the file.";
      return false;
    }
    out.push_back(entry);
    if (entry.directory && !CollectTree(entry.sector, entry.size, entry.path, depth + 1, out, visited, why)) return false;
  }
  return true;
}

}  // namespace detip::install::xdvdfs

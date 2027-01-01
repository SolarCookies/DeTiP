#include "install/image_file.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <string_view>
#include <utility>
#include <vector>

namespace detip::install {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kFirstPart = ".001";

class PartsFile final : public ImageFile {
 public:
  bool Add(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream || !stream.seekg(0, std::ios::end)) return false;
    const uint64_t length = uint64_t(stream.tellg());
    parts_.push_back({std::move(stream), size_, length});
    size_ += length;
    return true;
  }

  uint64_t Size() const override { return size_; }

  bool Read(uint64_t offset, void* buffer, size_t size) override {
    if (offset > size_ || size > size_ - offset) return false;
    char* to = static_cast<char*>(buffer);
    for (Part& part : parts_) {
      if (size == 0) break;
      if (offset >= part.start + part.length) continue;
      const size_t bytes = size_t(std::min<uint64_t>(size, part.start + part.length - offset));
      part.stream.clear();
      if (!part.stream.seekg(std::streamoff(offset - part.start), std::ios::beg) || !part.stream.read(to, std::streamsize(bytes))) return false;
      to += bytes;
      offset += bytes;
      size -= bytes;
    }
    return size == 0;
  }

 private:
  struct Part {
    std::ifstream stream;
    uint64_t start = 0;  // where it begins in the whole
    uint64_t length = 0;
  };

  std::vector<Part> parts_;
  uint64_t size_ = 0;
};

}  // namespace

std::unique_ptr<ImageFile> OpenImageFile(const fs::path& path) {
  auto file = std::make_unique<PartsFile>();
  if (!file->Add(path)) return nullptr;
  if (path.extension() == kFirstPart) {
    fs::path next = path;
    for (int part = 2; file->Add(next.replace_extension(std::format(".{:03}", part))); ++part) {}
  }
  return file;
}

}  // namespace detip::install

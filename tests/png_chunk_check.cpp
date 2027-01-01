// DeTiP native: a self test of the chunks a PNG file carries beside its picture (install/png.h), which the camera's photos
// keep crates in and which files from other people are read with: what was put in comes back, the picture is the same with
// and without it, and a file that is cut short, changed or made up by hand gives nothing instead of reading past its end.
//
// It prints every failed check and exits 1 when any failed.

#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "install/png.h"

namespace {

using namespace detip::install;
using Bytes = std::vector<uint8_t>;

constexpr std::array<char, 4> kType = {'d', 'p', 'C', 'r'};
constexpr std::array<char, 4> kOtherType = {'d', 'p', 'X', 'x'};
constexpr size_t kSignatureBytes = 8;

int g_failed = 0;

void Check(bool passed, const char* what) {
  if (!passed) {
    std::printf("FAILED: %s\n", what);
    ++g_failed;
  }
}

PngImage Picture() {
  PngImage image{.width = 7, .height = 5, .channels = 3, .pixels = {}};
  for (uint32_t i = 0; i < image.width * image.height * image.channels; ++i) {
    image.pixels.push_back(static_cast<uint8_t>(i * 37));
  }
  return image;
}

bool Holds(const Bytes& file, const std::array<char, 4>& type, const Bytes& wanted) {
  const std::optional<std::span<const uint8_t>> found = FindPngChunk(file, type);
  return found && Bytes(found->begin(), found->end()) == wanted;
}

// Each read is from a copy of exactly the bytes, so that one past the end is a fault under a memory checker.
bool FindsNothing(std::span<const uint8_t> file) {
  const Bytes copy(file.begin(), file.end());
  return !FindPngChunk(copy, kType);
}

}  // namespace

int main() {
  const PngImage image = Picture();
  const Bytes data = {1, 2, 3, 0, 255, 'I', 'E', 'N', 'D', 9};
  const std::array<PngChunk, 2> chunks = {PngChunk{kOtherType, {}}, PngChunk{kType, data}};
  const Bytes plain = EncodePng(image);
  const Bytes packed = EncodePng(image, chunks);

  Check(Holds(packed, kType, data), "a chunk comes back as it was");
  Check(Holds(packed, kOtherType, {}), "so does an empty one");
  Check(FindsNothing(plain), "a picture without the chunk has none");

  std::string why;
  const std::optional<PngImage> read = DecodePng(packed, &why);
  Check(read && read->width == image.width && read->height == image.height && read->pixels == image.pixels, "the picture is the same beside chunks");

  for (size_t length = 0; length < packed.size(); ++length) {
    Check(FindsNothing(std::span(packed).first(length)), "a file cut short has no chunk");
  }

  const size_t at = static_cast<size_t>(FindPngChunk(packed, kType)->data() - packed.data());
  for (size_t byte = at - 4; byte < at + data.size() + 4; ++byte) {
    Bytes changed = packed;
    changed[byte] ^= 0x10;
    Check(FindsNothing(changed), "a chunk whose bytes changed is not given");
  }

  for (size_t byte = at - 8; byte < at - 4; ++byte) {
    Bytes changed = packed;
    changed[byte] = 0xFF;
    Check(FindsNothing(changed), "a chunk longer than the file is not given");
  }

  Bytes endless(packed.begin(), packed.begin() + kSignatureBytes);
  endless.insert(endless.end(), {0xFF, 0xFF, 0xFF, 0xFF, 'd', 'p', 'C', 'r', 1, 2, 3, 4});
  Check(FindsNothing(endless), "nor is one of the greatest length");

  if (g_failed == 0) {
    std::printf("png_chunk_check: all passed\n");
  }
  return g_failed == 0 ? 0 : 1;
}

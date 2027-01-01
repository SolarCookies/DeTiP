#include "install/png.h"

#include <array>
#include <cstdlib>
#include <cstring>
#include <format>
#include <memory>
#include <string_view>

#include <miniz.h>

namespace detip::install {

namespace {

constexpr std::array<uint8_t, 8> kSignature = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
constexpr int kDeflateLevel = 6;
constexpr int kZlibWindowBits = 15;
constexpr uint32_t kMaxSide = 1u << 16;
constexpr size_t kChunkFrame = 12;  // a chunk's length, type and CRC

// The colour types of the 8 bit images this writes and reads, by channel count.
constexpr uint8_t kColourGrey = 0, kColourRgb = 2, kColourRgba = 6;

enum Filter : uint8_t { kNone = 0, kSub = 1, kUp = 2, kAverage = 3, kPaeth = 4, kFilterCount = 5 };

std::optional<uint8_t> ColourType(uint32_t channels) {
  switch (channels) {
    case 1: return kColourGrey;
    case 3: return kColourRgb;
    case 4: return kColourRgba;
    default: return std::nullopt;
  }
}

std::optional<uint32_t> ChannelsOf(uint8_t colour_type) {
  switch (colour_type) {
    case kColourGrey: return 1;
    case kColourRgb: return 3;
    case kColourRgba: return 4;
    default: return std::nullopt;
  }
}

void PutBig32(std::vector<uint8_t>& out, uint32_t value) {
  const uint8_t bytes[4] = {uint8_t(value >> 24), uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value)};
  out.insert(out.end(), bytes, bytes + 4);
}

uint32_t Big32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

void PutChunk(std::vector<uint8_t>& out, std::string_view type, std::span<const uint8_t> data) {
  PutBig32(out, uint32_t(data.size()));
  const size_t start = out.size();
  out.insert(out.end(), type.begin(), type.end());
  out.insert(out.end(), data.begin(), data.end());
  PutBig32(out, uint32_t(mz_crc32(MZ_CRC32_INIT, out.data() + start, out.size() - start)));
}

uint8_t PaethPredictor(int a, int b, int c) {
  const int p = a + b - c;
  const int pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
  if (pa <= pb && pa <= pc) return uint8_t(a);
  return uint8_t(pb <= pc ? b : c);
}

// The byte a filter predicts for one byte of a row, from the byte to its left (a), above (b) and above left (c).
uint8_t Predict(Filter filter, uint8_t a, uint8_t b, uint8_t c) {
  switch (filter) {
    case kSub: return a;
    case kUp: return b;
    case kAverage: return uint8_t((uint32_t(a) + b) / 2);
    case kPaeth: return PaethPredictor(a, b, c);
    default: return 0;
  }
}

// One row filtered: `row` and the row above it (`above`, zeros for the first), `bpp` bytes a pixel.
void FilterRow(Filter filter, const uint8_t* row, const uint8_t* above, size_t bytes, uint32_t bpp, uint8_t* out) {
  for (size_t i = 0; i < bytes; ++i) {
    const uint8_t a = i >= bpp ? row[i - bpp] : 0;
    const uint8_t c = i >= bpp ? above[i - bpp] : 0;
    out[i] = uint8_t(row[i] - Predict(filter, a, above[i], c));
  }
}

// The rows with each one's filter byte, the filter chosen by the smallest sum of the filtered bytes taken as signed.
std::vector<uint8_t> FilteredRows(const PngImage& image) {
  const size_t row_bytes = size_t(image.width) * image.channels;
  std::vector<uint8_t> out((row_bytes + 1) * image.height);
  const std::vector<uint8_t> zeros(row_bytes, 0);
  std::vector<uint8_t> trial(row_bytes);
  for (uint32_t y = 0; y < image.height; ++y) {
    const uint8_t* row = image.pixels.data() + y * row_bytes;
    const uint8_t* above = y > 0 ? row - row_bytes : zeros.data();
    uint8_t* dst = out.data() + y * (row_bytes + 1);
    uint64_t best = UINT64_MAX;
    for (uint8_t f = kNone; f < kFilterCount; ++f) {
      FilterRow(Filter(f), row, above, row_bytes, image.channels, trial.data());
      uint64_t cost = 0;
      for (const uint8_t value : trial) cost += uint64_t(std::abs(int(int8_t(value))));
      if (cost < best) {
        best = cost;
        dst[0] = f;
        std::memcpy(dst + 1, trial.data(), row_bytes);
      }
    }
  }
  return out;
}

struct FreeMiniz {
  void operator()(void* p) const { mz_free(p); }
};

}  // namespace

std::vector<uint8_t> EncodePng(const PngImage& image, std::span<const PngChunk> chunks) {
  const std::optional<uint8_t> colour = ColourType(image.channels);
  if (!colour || image.width == 0 || image.height == 0 || image.pixels.size() != size_t(image.width) * image.height * image.channels) return {};

  const std::vector<uint8_t> rows = FilteredRows(image);
  size_t deflated_bytes = 0;
  const int flags = int(tdefl_create_comp_flags_from_zip_params(kDeflateLevel, kZlibWindowBits, MZ_DEFAULT_STRATEGY));
  const std::unique_ptr<void, FreeMiniz> deflated(tdefl_compress_mem_to_heap(rows.data(), rows.size(), &deflated_bytes, flags));
  if (!deflated) return {};

  std::vector<uint8_t> header;
  PutBig32(header, image.width);
  PutBig32(header, image.height);
  header.insert(header.end(), {8, *colour, 0, 0, 0});  // bit depth, colour type, deflate, adaptive filters, no interlace

  std::vector<uint8_t> out(kSignature.begin(), kSignature.end());
  PutChunk(out, "IHDR", header);
  PutChunk(out, "IDAT", std::span<const uint8_t>(static_cast<const uint8_t*>(deflated.get()), deflated_bytes));
  for (const PngChunk& chunk : chunks) PutChunk(out, std::string_view(chunk.type.data(), chunk.type.size()), chunk.data);
  PutChunk(out, "IEND", {});
  return out;
}

std::optional<std::span<const uint8_t>> FindPngChunk(std::span<const uint8_t> file, const std::array<char, 4>& type) {
  if (file.size() < kSignature.size() || std::memcmp(file.data(), kSignature.data(), kSignature.size()) != 0) return std::nullopt;
  std::optional<std::span<const uint8_t>> found;
  for (size_t at = kSignature.size(); file.size() - at >= kChunkFrame;) {
    const uint32_t length = Big32(file.data() + at);
    if (length > file.size() - at - kChunkFrame) return std::nullopt;
    const uint8_t* name = file.data() + at + 4;
    const uint8_t* data = name + 4;
    if (std::memcmp(name, "IEND", 4) == 0) return found;
    if (!found && std::memcmp(name, type.data(), type.size()) == 0) {
      if (uint32_t(mz_crc32(MZ_CRC32_INIT, name, size_t(length) + 4)) != Big32(data + length)) return std::nullopt;
      found = std::span<const uint8_t>(data, length);
    }
    at += size_t(length) + kChunkFrame;
  }
  return std::nullopt;
}

std::optional<PngImage> DecodePng(std::span<const uint8_t> file, std::string* why) {
  if (file.size() < kSignature.size() || std::memcmp(file.data(), kSignature.data(), kSignature.size()) != 0) {
    *why = "no PNG signature";
    return std::nullopt;
  }
  PngImage image;
  std::vector<uint8_t> compressed;
  bool header = false, end = false;
  for (size_t at = kSignature.size(); !end;) {
    if (at + 12 > file.size()) {
      *why = "the chunks end before IEND";
      return std::nullopt;
    }
    const uint32_t length = Big32(file.data() + at);
    if (length > file.size() - at - 12) {
      *why = "a chunk runs past the file";
      return std::nullopt;
    }
    const std::string_view type(reinterpret_cast<const char*>(file.data() + at + 4), 4);
    const uint8_t* data = file.data() + at + 8;
    if (uint32_t(mz_crc32(MZ_CRC32_INIT, file.data() + at + 4, length + 4)) != Big32(data + length)) {
      *why = std::format("the {} chunk's CRC is wrong", type);
      return std::nullopt;
    }
    if (type == "IHDR" && length == 13) {
      image.width = Big32(data);
      image.height = Big32(data + 4);
      const std::optional<uint32_t> channels = ChannelsOf(data[9]);
      if (data[8] != 8 || !channels || data[10] != 0 || data[11] != 0 || data[12] != 0) {
        *why = std::format("bit depth {}, colour type {}, interlace {}: not an image this reads", data[8], data[9], data[12]);
        return std::nullopt;
      }
      image.channels = *channels;
      header = true;
    } else if (type == "IDAT") {
      compressed.insert(compressed.end(), data, data + length);
    } else if (type == "IEND") {
      end = true;
    }
    at += size_t(length) + 12;
  }
  if (!header || image.width == 0 || image.height == 0 || image.width > kMaxSide || image.height > kMaxSide) {
    *why = "no usable IHDR";
    return std::nullopt;
  }

  size_t inflated_bytes = 0;
  const std::unique_ptr<void, FreeMiniz> inflated(tinfl_decompress_mem_to_heap(compressed.data(), compressed.size(), &inflated_bytes, TINFL_FLAG_PARSE_ZLIB_HEADER));
  const size_t row_bytes = size_t(image.width) * image.channels;
  if (!inflated || inflated_bytes != (row_bytes + 1) * image.height) {
    *why = "the image data does not inflate to its rows";
    return std::nullopt;
  }
  const uint8_t* rows = static_cast<const uint8_t*>(inflated.get());
  image.pixels.resize(row_bytes * image.height);
  const std::vector<uint8_t> zeros(row_bytes, 0);
  for (uint32_t y = 0; y < image.height; ++y) {
    const uint8_t filter = rows[y * (row_bytes + 1)];
    const uint8_t* src = rows + y * (row_bytes + 1) + 1;
    uint8_t* row = image.pixels.data() + y * row_bytes;
    const uint8_t* above = y > 0 ? row - row_bytes : zeros.data();
    if (filter >= kFilterCount) {
      *why = std::format("row {} has filter {}", y, filter);
      return std::nullopt;
    }
    for (size_t i = 0; i < row_bytes; ++i) {
      const uint8_t a = i >= image.channels ? row[i - image.channels] : 0;
      const uint8_t c = i >= image.channels ? above[i - image.channels] : 0;
      row[i] = uint8_t(src[i] + Predict(Filter(filter), a, above[i], c));
    }
  }
  return image;
}

}  // namespace detip::install

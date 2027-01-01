#include "render/rhi/block_transcode.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

namespace detip::native::render::rhi {

namespace {

constexpr uint32_t kTexels = 16;  // a block's

// ASTC (the Khronos data format specification, chapter 23). Only what BC blocks need is written: one partition, a
// weight for each of the 4 x 4 texels, and the two end colours given directly.

constexpr uint32_t kAstcBytes = 16;
constexpr uint32_t kDirectRgb = 8;    // colour endpoint modes
constexpr uint32_t kDirectRgba = 12;

// How a block's weights are kept: the block mode's bits for a 4 x 4 grid, and the integer sequence of each weight.
struct WeightMode {
  uint32_t block_mode;
  uint32_t levels;
  uint32_t bits;  // plain bits of a weight
  bool trits;     // a base 3 digit above them
};

constexpr WeightMode kThreeWeights = {0x051, 3, 0, true};
constexpr WeightMode kFourWeights = {0x042, 4, 2, false};
constexpr WeightMode kSixteenWeights = {0x242, 16, 4, false};
constexpr uint32_t kTwoPlanes = 0x400;  // the block mode's bit of a second weight a texel, here the alpha's

// How an end colour's channel is kept. The decoder works out which one from the bits the weights leave: the finest that
// fits, so each block layout below goes with exactly one of these.
struct ColourMode {
  uint32_t bits;
  bool trits;
};

constexpr ColourMode k256Values = {8, false};
constexpr ColourMode k128Values = {7, false};
constexpr ColourMode k48Values = {4, true};

// Five base 3 digits as the 8 bits ASTC packs them in, found by running the specification's decoder over every byte.
// The smallest byte is kept, whose upper bits are clear where the last digits are, as a shortened run needs.
std::array<uint8_t, 5> DecodeTrits(uint32_t packed) {
  const auto bit = [packed](uint32_t i) { return (packed >> i) & 1u; };
  std::array<uint8_t, 5> trits;
  uint32_t c;
  if (((packed >> 2) & 7u) == 7u) {
    c = (((packed >> 5) & 7u) << 2) | (packed & 3u);
    trits[4] = 2;
    trits[3] = 2;
  } else {
    c = packed & 0x1Fu;
    if (((packed >> 5) & 3u) == 3u) {
      trits[4] = 2;
      trits[3] = uint8_t(bit(7));
    } else {
      trits[4] = uint8_t(bit(7));
      trits[3] = uint8_t((packed >> 5) & 3u);
    }
  }
  const auto c_bit = [c](uint32_t i) { return (c >> i) & 1u; };
  if ((c & 3u) == 3u) {
    trits[2] = 2;
    trits[1] = uint8_t(c_bit(4));
    trits[0] = uint8_t((c_bit(3) << 1) | (c_bit(2) & ~c_bit(3) & 1u));
  } else if (((c >> 2) & 3u) == 3u) {
    trits[2] = 2;
    trits[1] = 2;
    trits[0] = uint8_t(c & 3u);
  } else {
    trits[2] = uint8_t(c_bit(4));
    trits[1] = uint8_t((c >> 2) & 3u);
    trits[0] = uint8_t((c_bit(1) << 1) | (c_bit(0) & ~c_bit(1) & 1u));
  }
  return trits;
}

constexpr uint32_t kTritRuns = 3 * 3 * 3 * 3 * 3;

const std::array<uint8_t, kTritRuns>& PackedTrits() {
  static const std::array<uint8_t, kTritRuns> table = [] {
    std::array<uint8_t, kTritRuns> packed = {};
    for (int byte = 255; byte >= 0; --byte) {
      const std::array<uint8_t, 5> t = DecodeTrits(uint32_t(byte));
      packed[t[0] + 3 * (t[1] + 3 * (t[2] + 3 * (t[3] + 3 * t[4])))] = uint8_t(byte);
    }
    return packed;
  }();
  return table;
}

// 128 bits written from the lowest up.
class BitWriter {
 public:
  void Put(uint32_t value, uint32_t count) {
    for (uint32_t i = 0; i < count && at_ < 128; ++i, ++at_) {
      words_[at_ / 64] |= uint64_t((value >> i) & 1u) << (at_ % 64);
    }
  }
  void MoveTo(uint32_t bit) { at_ = bit; }
  uint32_t at() const { return at_; }
  const std::array<uint64_t, 2>& words() const { return words_; }

 private:
  std::array<uint64_t, 2> words_ = {};
  uint32_t at_ = 0;
};

// An integer sequence: each value's plain bits, and with trits five values' digits shared out between them.
void PutSequence(BitWriter& out, std::span<const uint8_t> values, uint32_t bits, bool trits) {
  if (!trits) {
    for (const uint8_t value : values) {
      out.Put(value, bits);
    }
    return;
  }
  constexpr uint32_t kDigitBits[5] = {2, 2, 1, 2, 1};
  for (size_t first = 0; first < values.size(); first += 5) {
    const size_t count = std::min<size_t>(5, values.size() - first);
    uint32_t run = 0;
    for (size_t i = count; i-- > 0;) {
      run = run * 3 + (values[first + i] >> bits);
    }
    uint32_t packed = PackedTrits()[run];
    for (size_t i = 0; i < count; ++i) {
      out.Put(values[first + i] & ((1u << bits) - 1), bits);
      out.Put(packed, kDigitBits[i]);
      packed >>= kDigitBits[i];
    }
  }
}

uint64_t Reversed(uint64_t v) {
  uint64_t r = 0;
  for (int i = 0; i < 64; ++i, v >>= 1) {
    r = (r << 1) | (v & 1);
  }
  return r;
}

// What the decoder makes of a stored channel, 0 to 255.
uint8_t ExpandChannel(uint32_t stored, const ColourMode& mode) {
  if (!mode.trits) {
    return mode.bits == 8 ? uint8_t(stored) : uint8_t((stored << 1) | (stored >> 6));
  }
  // A digit over 4 bits dcba, the specification's table: A the lowest bit nine times, B dcb000dcb, C 22.
  const uint32_t digit = stored >> 4;
  const uint32_t a = (stored & 1u) ? 0x1FFu : 0u;
  const uint32_t dcb = (stored >> 1) & 7u;
  const uint32_t t = (digit * 22 + ((dcb << 6) | dcb)) ^ a;
  return uint8_t((a & 0x80u) | (t >> 2));
}

// The stored channel nearest each of 0 to 255.
std::array<uint8_t, 256> NearestStored(const ColourMode& mode) {
  const uint32_t count = (mode.trits ? 3u : 1u) << mode.bits;
  std::array<uint8_t, 256> nearest = {};
  for (int wanted = 0; wanted < 256; ++wanted) {
    int best = 256;
    for (uint32_t stored = 0; stored < count; ++stored) {
      const int error = std::abs(int(ExpandChannel(stored, mode)) - wanted);
      if (error < best) {
        best = error;
        nearest[size_t(wanted)] = uint8_t(stored);
      }
    }
  }
  return nearest;
}

uint8_t StoredChannel(uint8_t wanted, const ColourMode& mode) {
  static const std::array<uint8_t, 256> with48 = NearestStored(k48Values);
  static const std::array<uint8_t, 256> with128 = NearestStored(k128Values);
  return mode.bits == 8 ? wanted : mode.bits == 7 ? with128[wanted] : with48[wanted];
}

using Colour = std::array<uint8_t, 4>;
using Weights = std::array<uint8_t, kTexels>;

// One ASTC block between two end colours; `alpha_weights` where the alpha runs on its own.
void WriteAstc(Colour from, Colour to, uint32_t channels, const ColourMode& colour_mode, const WeightMode& mode, Weights weights, Weights* alpha_weights, uint8_t* out) {
  std::array<uint8_t, 4> a = {};
  std::array<uint8_t, 4> b = {};
  int sum_a = 0;
  int sum_b = 0;
  for (uint32_t c = 0; c < channels; ++c) {
    a[c] = StoredChannel(from[c], colour_mode);
    b[c] = StoredChannel(to[c], colour_mode);
    if (c < 3) {
      sum_a += ExpandChannel(a[c], colour_mode);
      sum_b += ExpandChannel(b[c], colour_mode);
    }
  }
  if (sum_b < sum_a) {
    // The brighter end has to come second (the other order means something else): both turned around.
    std::swap(a, b);
    for (uint32_t i = 0; i < kTexels; ++i) {
      weights[i] = uint8_t(mode.levels - 1 - weights[i]);
      if (alpha_weights) {
        (*alpha_weights)[i] = uint8_t(mode.levels - 1 - (*alpha_weights)[i]);
      }
    }
  }

  std::array<uint8_t, 8> ends = {};
  for (uint32_t c = 0; c < channels; ++c) {
    ends[c * 2] = a[c];
    ends[c * 2 + 1] = b[c];
  }
  std::array<uint8_t, kTexels * 2> run = {};
  const uint32_t planes = alpha_weights ? 2 : 1;
  for (uint32_t i = 0; i < kTexels; ++i) {
    run[i * planes] = weights[i];
    if (alpha_weights) {
      run[i * planes + 1] = (*alpha_weights)[i];
    }
  }

  // The weights run from the block's top bit down.
  BitWriter top;
  PutSequence(top, std::span(run).first(kTexels * planes), mode.bits, mode.trits);

  BitWriter block;
  block.Put(mode.block_mode | (alpha_weights ? kTwoPlanes : 0u), 11);
  block.Put(0, 2);  // one partition
  block.Put(channels == 4 ? kDirectRgba : kDirectRgb, 4);
  PutSequence(block, std::span(ends).first(channels * 2), colour_mode.bits, colour_mode.trits);
  if (alpha_weights) {
    block.MoveTo(128 - top.at() - 2);
    block.Put(3, 2);  // the second weights are the alpha's
  }
  const std::array<uint64_t, 2> words = {block.words()[0] | Reversed(top.words()[1]), block.words()[1] | Reversed(top.words()[0])};
  std::memcpy(out, words.data(), kAstcBytes);
}

// BC1's colour block, and the one BC2 and BC3 hold after their alpha.
struct ColourBlock {
  Colour ends[2];
  bool three;      // the ends and their middle, the fourth index black and clear
  Weights index;   // each texel's 2 bits
};

Colour Expand565(uint32_t c) {
  const uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  return {uint8_t((r << 3) | (r >> 2)), uint8_t((g << 2) | (g >> 4)), uint8_t((b << 3) | (b >> 2)), 255};
}

ColourBlock ReadColourBlock(const uint8_t* block, bool always_four) {
  const uint32_t c0 = block[0] | uint32_t(block[1]) << 8;
  const uint32_t c1 = block[2] | uint32_t(block[3]) << 8;
  ColourBlock read;
  read.ends[0] = Expand565(c0);
  read.ends[1] = Expand565(c1);
  read.three = !always_four && c0 <= c1;
  for (uint32_t i = 0; i < kTexels; ++i) {
    read.index[i] = uint8_t((block[4 + i / 4] >> (i % 4 * 2)) & 3);
  }
  return read;
}

// The index's place between the two ends, in the weight mode's levels.
constexpr uint8_t kOfFour[4] = {0, 3, 1, 2};
constexpr uint8_t kOfThree[4] = {0, 2, 1, 0};

Weights Mapped(const Weights& index, const uint8_t (&map)[4]) {
  Weights weights;
  for (uint32_t i = 0; i < kTexels; ++i) {
    weights[i] = map[index[i]];
  }
  return weights;
}

void TranscodeBc1(const uint8_t* block, uint8_t* out) {
  const ColourBlock colour = ReadColourBlock(block, false);
  if (!colour.three) {
    WriteAstc(colour.ends[0], colour.ends[1], 3, k256Values, kFourWeights, Mapped(colour.index, kOfFour), nullptr, out);
    return;
  }
  const Weights weights = Mapped(colour.index, kOfThree);
  const size_t clear = size_t(std::count(colour.index.begin(), colour.index.end(), uint8_t(3)));
  if (clear == 0) {
    WriteAstc(colour.ends[0], colour.ends[1], 3, k256Values, kThreeWeights, weights, nullptr, out);
    return;
  }
  if (clear == kTexels) {
    WriteAstc({0, 0, 0, 0}, {0, 0, 0, 0}, 4, k256Values, kFourWeights, Weights{}, nullptr, out);
    return;
  }
  // Clear texels keep the first end's colour rather than black: only their filtered edges could show either.
  Weights alpha;
  for (uint32_t i = 0; i < kTexels; ++i) {
    alpha[i] = colour.index[i] == 3 ? 0 : 2;
  }
  Colour from = colour.ends[0];
  from[3] = 0;
  WriteAstc(from, colour.ends[1], 4, k128Values, kThreeWeights, weights, &alpha, out);
}

// A colour block with an alpha a texel (BC2, BC3).
void TranscodeWithAlpha(const ColourBlock& colour, const std::array<uint8_t, kTexels>& alpha, uint8_t* out) {
  const auto [low, high] = std::minmax_element(alpha.begin(), alpha.end());
  Colour from = colour.ends[0];
  Colour to = colour.ends[1];
  from[3] = *low;
  to[3] = *high;
  const Weights weights = Mapped(colour.index, kOfFour);
  if (*low == *high) {
    WriteAstc(from, to, 4, k256Values, kFourWeights, weights, nullptr, out);
    return;
  }
  const uint32_t range = uint32_t(*high) - *low;
  const auto alpha_in = [&](uint32_t levels) {
    Weights in;
    for (uint32_t i = 0; i < kTexels; ++i) {
      in[i] = uint8_t(((uint32_t(alpha[i]) - *low) * (levels - 1) + range / 2) / range);
    }
    return in;
  };
  const bool flat = std::all_of(colour.index.begin(), colour.index.end(), [&](uint8_t index) { return index == colour.index[0]; });
  if (flat || colour.ends[0] == colour.ends[1]) {
    // One colour (an icon, a glyph, a particle): all the weights go to the alpha, 16 steps of it.
    for (uint32_t c = 0; c < 3; ++c) {
      from[c] = to[c] = uint8_t((colour.ends[0][c] * (3u - weights[0]) + colour.ends[1][c] * weights[0] + 1) / 3);
    }
    WriteAstc(from, to, 4, k48Values, kSixteenWeights, alpha_in(16), nullptr, out);
    return;
  }
  Weights alpha_weights = alpha_in(4);
  WriteAstc(from, to, 4, k48Values, kFourWeights, weights, &alpha_weights, out);
}

// BC3's alpha block, and the one or two channels of BC4 and BC5.
std::array<uint8_t, kTexels> ReadChannelBlock(const uint8_t* block) {
  const uint32_t a = block[0];
  const uint32_t b = block[1];
  std::array<uint8_t, 8> steps = {uint8_t(a), uint8_t(b), 0, 0, 0, 0, 0, 255};
  const uint32_t between = a > b ? 7 : 5;
  for (uint32_t i = 1; i < between; ++i) {
    steps[i + 1] = uint8_t((a * (between - i) + b * i + between / 2) / between);
  }
  uint64_t bits = 0;
  std::memcpy(&bits, block + 2, 6);
  std::array<uint8_t, kTexels> values;
  for (uint32_t i = 0; i < kTexels; ++i) {
    values[i] = steps[(bits >> (i * 3)) & 7];
  }
  return values;
}

std::array<uint8_t, kTexels> ReadExplicitAlpha(const uint8_t* block) {
  std::array<uint8_t, kTexels> values;
  for (uint32_t i = 0; i < kTexels; ++i) {
    values[i] = uint8_t(((block[i / 2] >> (i % 2 * 4)) & 15) * 17);
  }
  return values;
}

// Blocks of one or two channels as plain texels.
std::vector<uint8_t> UnpackChannels(uint32_t channels, uint32_t width, uint32_t height, std::span<const uint8_t> data) {
  constexpr size_t kChannelBytes = 8;
  const uint32_t across = (width + 3) / 4;
  std::vector<uint8_t> out(size_t(width) * height * channels);
  for (size_t at = 0, n = 0; at + kChannelBytes <= data.size(); at += kChannelBytes, ++n) {
    const uint32_t channel = uint32_t(n % channels);
    const uint32_t left = uint32_t(n / channels % across) * 4;
    const uint32_t top = uint32_t(n / channels / across) * 4;
    const std::array<uint8_t, kTexels> values = ReadChannelBlock(data.data() + at);
    for (uint32_t y = top; y < std::min(top + 4, height); ++y) {
      for (uint32_t x = left; x < std::min(left + 4, width); ++x) {
        out[(size_t(y) * width + x) * channels + channel] = values[(y - top) * 4 + (x - left)];
      }
    }
  }
  return out;
}

}  // namespace

Format TranscodedFormat(Format format) {
  switch (format) {
    case Format::kBC1:
    case Format::kBC2:
    case Format::kBC3: return Format::kASTC4x4;
    case Format::kBC4: return Format::kR8;
    case Format::kBC5: return Format::kRG8;
    default: return format;
  }
}

std::vector<uint8_t> Transcode(Format format, uint32_t width, uint32_t height, std::span<const uint8_t> data) {
  if (format == Format::kBC4 || format == Format::kBC5) {
    return UnpackChannels(format == Format::kBC5 ? 2 : 1, width, height, data);
  }
  if (TranscodedFormat(format) != Format::kASTC4x4) {
    return {data.begin(), data.end()};
  }
  const size_t block_bytes = InfoOf(format).block_bytes;
  std::vector<uint8_t> out(data.size() / block_bytes * kAstcBytes);
  uint8_t* to = out.data();
  for (size_t at = 0; at + block_bytes <= data.size(); at += block_bytes, to += kAstcBytes) {
    const uint8_t* block = data.data() + at;
    if (format == Format::kBC1) {
      TranscodeBc1(block, to);
    } else {
      TranscodeWithAlpha(ReadColourBlock(block + 8, true), format == Format::kBC2 ? ReadExplicitAlpha(block) : ReadChannelBlock(block), to);
    }
  }
  return out;
}

}  // namespace detip::native::render::rhi

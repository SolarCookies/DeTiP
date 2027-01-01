#include "install/anim/bitstream.h"

#include <bit>
#include <map>

namespace detip::install::anim {

namespace {

// The header fields.
constexpr uint32_t kShifts = 4, kDefaults = 8, kChannelStream = 0x0C, kBaseStream = 0x10, kBitCounts = 0x14;
constexpr uint32_t kFrameHeader = 0x18, kFrameOffset = 0x1A, kFrameSize = 0x1C, kInputStride = 0x1E, kRecords = 0x22, kFrames = 0x24, kHiPrecision = 0x26;
constexpr uint32_t kHeaderBytes = 0x28;

// A flag byte covers three components: bits 7 to 5 say a component is animated, bits 4 to 2 that it has only its
// base value, bits 1 and 0 how the next six go.
constexpr uint32_t kFirstComponentBit = 0x80;
constexpr uint32_t kPastLastComponentBit = 0x10;
constexpr uint32_t kBaseOnlyShift = 3;
constexpr uint32_t kGroupMask = 3;
constexpr uint32_t kGroupConstantSix = 0, kGroupConstantThenFlags = 1, kGroupFlagsThenConstant = 2, kGroupFlagsTwice = 3;
constexpr int32_t kComponentsPerGroup = 9;
constexpr int32_t kComponentsPerFlags = 3;

// The guest's slw and srw: 0 for a shift of 32 to 63.
uint32_t ShiftLeft(uint32_t value, uint32_t shift) { return (shift & 0x20) != 0 ? 0 : value << (shift & 0x1F); }
uint32_t ShiftRight(uint32_t value, uint32_t shift) { return (shift & 0x20) != 0 ? 0 : value >> (shift & 0x1F); }

// The decoder's state for one frame (BitstreamDecompressor and its marker, for frames[1] only).
class Decoder {
 public:
  Decoder(const AssetReader& r, const BitstreamHeader& h, uint32_t frame) : r_(r), h_(h) {
    // SetStreams: the frame's stream at its address, word aligned, the rest of the address as the bit offset.
    const uint32_t address = frame * h.frame_size + h.frame_offset + h.frame_header + h.base_stream;
    stream_ = address & 0xFFFFFFFCu;
    bit_offset_ = uint8_t((address << 3) & 0x18);
    out_.first_word = stream_;
    // bitstreamDecompress: the streams from the header, the nibble reader at its low half.
    channel_stream_ = h.channel_stream;
    base_stream_ = h.base_stream;
    base_stream32_ = h.base_stream;
    bit_count_stream_ = h.bit_counts;
    high_low_ = 0;
  }

  DecodedFrame Run(uint32_t records);

 private:
  float Shift(uint32_t component) const { return r_.F32(h_.shifts + component * 4); }
  float Default(uint32_t component) const { return r_.F32(h_.defaults + component * 4); }

  // The next base value: 32 bits for a high precision header, else 16, both signed.
  float NextBase() {
    int32_t value;
    if (h_.hi_precision) {
      value = r_.I32(base_stream32_);
      base_stream32_ += 4;
    } else {
      value = r_.I16(base_stream_);
      base_stream_ += 2;
    }
    return float(double(value));
  }

  // The bits of the next component: a byte plus one, or the next nibble plus one, low nibble first.
  uint8_t NextBitCount() {
    if (h_.hi_precision) {
      const uint32_t count = r_.U8(bit_count_stream_);
      bit_count_stream_ += 1;
      return uint8_t(count + 1);
    }
    const uint32_t packed = r_.U8(bit_count_stream_);
    bit_count_stream_ += high_low_;
    const uint32_t nibble = ShiftRight(packed, (high_low_ << 2) & 0xFC) & 0xF;
    high_low_ = high_low_ == 0 ? 1 : 0;
    return uint8_t(nibble + 1);
  }

  // DecodeBitstream for frame 1: numBits read across the word and the next from the bit offset, then the stream moves
  // on by numBits.
  uint32_t ReadBits(uint8_t num_bits) {
    const uint32_t next = r_.Has(stream_ + 4, 4) ? r_.U32(stream_ + 4) : 0;
    const uint32_t word = r_.U32(stream_);
    const uint32_t mask = ShiftLeft(1, num_bits) - 1;
    const uint32_t offset = bit_offset_;
    const uint32_t high = ShiftLeft(next << 1, 31 - offset);
    const uint32_t value = (high | ShiftRight(word, offset)) & mask;
    out_.reads.push_back({stream_ - out_.first_word, uint8_t(offset), num_bits, value});
    const uint32_t moved = (bit_offset_ + uint32_t(num_bits)) & 0xFF;
    bit_offset_ = uint8_t(moved & 0x1F);
    stream_ = ((moved >> 3) & 0x1C) + stream_;
    return value;
  }

  // DecompressData: the three components of the flag byte at the channel stream from the input index.
  void DecodeFlags() {
    const uint32_t flags = r_.U8(channel_stream_);
    for (uint32_t bit = kFirstComponentBit; bit != kPastLastComponentBit; bit >>= 1, input_ = (input_ + 1) & 0xFFFF) {
      if (input_ >= h_.components) break;
      if ((flags & bit) != 0 && !h_.has_bases) out_.complete = false;
      const float shift = Shift(input_);
      float value;
      if ((flags & bit) == 0) {
        value = Default(input_);
      } else if (((bit >> kBaseOnlyShift) & flags) != 0) {
        value = NextBase() * shift;
      } else {
        const float base = NextBase();
        const uint8_t bits = NextBitCount();
        const uint32_t read = ReadBits(bits);
        const float sum = float(double(int64_t(read))) + base;
        value = sum * shift;
      }
      Put(value, (flags & bit) != 0);
    }
  }

  // ConstantChannels: the defaults of components first to end (and the inputstride).
  void Constants(int32_t first, int32_t end) {
    for (int32_t component = first; component < int32_t(h_.components) && component < end; ++component) {
      Put(Default(uint32_t(component)), false);
      input_ = (input_ + 1) & 0xFFFF;
    }
  }

  // The next component's value, and whether the stream holds it (its flag bit set).
  void Put(float value, bool held) {
    if (output_ < record_.size()) {
      record_[output_] = value;
      present_[output_] = held ? 1 : 0;
    }
    ++output_;
  }

  const AssetReader& r_;
  const BitstreamHeader& h_;
  uint32_t stream_ = 0;
  uint8_t bit_offset_ = 0;
  uint32_t channel_stream_ = 0, base_stream_ = 0, base_stream32_ = 0, bit_count_stream_ = 0, high_low_ = 0;
  uint32_t input_ = 0, output_ = 0;
  std::vector<float> record_;
  std::vector<uint8_t> present_;
  DecodedFrame out_;
};

DecodedFrame Decoder::Run(uint32_t records) {
  out_.values.reserve(size_t(records) * h_.components);
  out_.present.reserve(size_t(records) * h_.components);
  for (uint32_t record = 0; record < records; ++record) {
    record_.assign(h_.components, 0.0f);
    present_.assign(h_.components, 0);
    output_ = 0;
    input_ = 0;
    for (int32_t next = kComponentsPerFlags; next - kComponentsPerFlags < int32_t(h_.components); next += kComponentsPerGroup) {
      DecodeFlags();
      const uint32_t group = r_.U8(channel_stream_) & kGroupMask;
      if (group == kGroupConstantSix) {
        Constants(next, next + 2 * kComponentsPerFlags);
      } else if (group == kGroupConstantThenFlags) {
        Constants(next, next + kComponentsPerFlags);
        ++channel_stream_;
        DecodeFlags();
      } else if (group == kGroupFlagsThenConstant) {
        ++channel_stream_;
        DecodeFlags();
        Constants(next + kComponentsPerFlags, next + 2 * kComponentsPerFlags);
      } else if (group == kGroupFlagsTwice) {
        ++channel_stream_;
        DecodeFlags();
        ++channel_stream_;
        DecodeFlags();
      }
      ++channel_stream_;
    }
    out_.values.insert(out_.values.end(), record_.begin(), record_.end());
    out_.present.insert(out_.present.end(), present_.begin(), present_.end());
  }
  return std::move(out_);
}

}  // namespace

std::optional<BitstreamHeader> BitstreamHeader::Read(const AssetReader& r, uint32_t at, std::string* why) {
  if (!r.Has(at, kHeaderBytes)) {
    *why = "the bitstream header runs past the asset";
    return std::nullopt;
  }
  BitstreamHeader h;
  const std::optional<uint32_t> shifts = r.DataPointer(at + kShifts), defaults = r.DataPointer(at + kDefaults), channels = r.DataPointer(at + kChannelStream);
  const std::optional<uint32_t> bases = r.DataPointer(at + kBaseStream), counts = r.DataPointer(at + kBitCounts);
  // A stream that animates no component (no bits a frame) may have no bit counts, nor base values when it holds no
  // component at all; the decoder notes a frame that would read one (DecodedFrame::complete).
  const bool bitless = r.U16(at + kFrameSize) == 0;
  if (!shifts || !defaults || !channels || ((!bases || !counts) && !bitless)) {
    *why = "a stream pointer of the bitstream header is not relocated";
    return std::nullopt;
  }
  h.shifts = *shifts;
  h.defaults = *defaults;
  h.channel_stream = *channels;
  h.base_stream = bases.value_or(0);
  h.has_bases = bases.has_value();
  h.bit_counts = counts.value_or(0);
  h.frame_header = r.U16(at + kFrameHeader);
  h.frame_offset = r.U16(at + kFrameOffset);
  h.frame_size = r.U16(at + kFrameSize);
  h.components = r.U16(at + kInputStride);
  h.records = r.U16(at + kRecords);
  h.frames = r.U16(at + kFrames);
  h.hi_precision = r.U8(at + kHiPrecision) != 0;
  return h;
}

DecodedFrame DecodeFrame(const AssetReader& r, const BitstreamHeader& header, uint32_t records, uint32_t frame) { return Decoder(r, header, frame).Run(records); }

bool Reencode(const AssetReader& r, const DecodedFrame& frame, uint64_t* bits_checked) {
  // The words the reads touched, rebuilt from the values alone, and which of their bits were read.
  std::map<uint32_t, std::pair<uint32_t, uint32_t>> words;  // offset from the frame's first word: (value, mask)
  for (const BitRead& read : frame.reads) {
    const uint32_t mask = read.bits >= 32 ? 0xFFFFFFFFu : (1u << read.bits) - 1;
    auto& low = words[read.byte];
    low.first |= (read.value & mask) << read.bit;
    low.second |= mask << read.bit;
    if (read.bit + uint32_t(read.bits) > 32 && read.bit > 0) {
      auto& high = words[read.byte + 4];
      high.first |= (read.value & mask) >> (32 - read.bit);
      high.second |= mask >> (32 - read.bit);
    }
  }
  bool same = true;
  for (const auto& [offset, word] : words) {
    const uint32_t stored = r.Has(frame.first_word + offset, 4) ? r.U32(frame.first_word + offset) : 0;
    if ((stored & word.second) != word.first) same = false;
    if (bits_checked) *bits_checked += uint64_t(std::popcount(word.second));
  }
  return same;
}

}  // namespace detip::install::anim

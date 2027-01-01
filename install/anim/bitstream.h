#pragma once

// The bitstream codec of the game's animations (BITSTREAM32 and QUAT_BITSTREAM32, docs/native_install.md 2.5), decoded
// on the host once, at install. A port of the stage 1 decoder's plain path (stage 1 lib/bitstream/bitstream.cpp:
// SetStreams, DecodeBitstream, DecompressData, DecompressChannels), driven as bitstreamDecompress drives it with one
// frame (frame mask 2, frames[1] the frame wanted), no joint map, no channel mask and no dequantise or interpolation
// function: every animated component of every record is (its bits + its base value) * its shift, a component with
// only a base value is base * shift, and one the stream leaves alone is its default.
//
// The header (what the timeVaryingData's data points at): +4 the shifts, +8 the defaults, +0x0C the channel stream
// (flag bytes), +0x10 the base values (then the frames' data), +0x14 the bit counts, +0x18 the bytes before the first
// frame, +0x1A the frame offset, +0x1C the bytes a frame, +0x1E the components a record (inputstride), +0x22 the
// records, +0x24 the frames, +0x26 hiPrecision (32 bit base values and a bit count byte a component, else 16 bit and a
// nibble).
//
// Besides the floats, the decoder records where every component's bits were read, so a test can write them back into
// an empty frame and compare it with the stream's own bytes (Reencode).

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "install/asset_reader.h"

namespace detip::install::anim {

struct BitstreamHeader {
  uint32_t shifts = 0;          // offsets in the asset's .data
  uint32_t defaults = 0;
  uint32_t channel_stream = 0;
  uint32_t base_stream = 0;
  uint32_t bit_counts = 0;
  uint16_t frame_header = 0;
  uint16_t frame_offset = 0;
  uint16_t frame_size = 0;
  uint16_t components = 0;      // per record (inputstride)
  uint16_t records = 0;
  uint16_t frames = 0;
  bool hi_precision = false;
  bool has_bases = true;       // a stream that holds no component (no bits a frame) may have no base values

  // Reads the header at `at` of the reader's .data; none, with `why`, when its streams are not there.
  static std::optional<BitstreamHeader> Read(const AssetReader& r, uint32_t at, std::string* why);
};

// One read of a component's bits in a frame: where in the frame's bytes, how many, and the value read.
struct BitRead {
  uint32_t byte = 0;    // the word's offset from the frame's first byte, word aligned in the asset
  uint8_t bit = 0;      // the bit offset in the word, from its low end
  uint8_t bits = 0;
  uint32_t value = 0;
};

struct DecodedFrame {
  std::vector<float> values;     // records * components
  std::vector<uint8_t> present;  // records * components: 1 for a component the stream holds (its flag bit set: animated
                                 // or a base value alone), 0 for one left at its default; the same in every frame
  std::vector<BitRead> reads;    // in read order
  uint32_t first_word = 0;       // the frame's first word, as an offset in .data
  bool complete = true;          // false when a component the stream holds has no base value to read
};

// Decodes frame `frame` of the stream: `records` records of `components` floats.
DecodedFrame DecodeFrame(const AssetReader& r, const BitstreamHeader& header, uint32_t records, uint32_t frame);

// Writes a frame's reads back into zeroed words and compares them, over the bits read, with the stream's own bytes:
// true when every bit matches. `bits_checked` counts the bits compared.
bool Reencode(const AssetReader& r, const DecodedFrame& frame, uint64_t* bits_checked);

}  // namespace detip::install::anim

// math_keys, native: packed key channels, as the math library decodes them into the bitstream codec's frame cache, and
// a setter of the decoder (its "options block").
//
// A channel set holds inputstride components per channel. Each channel record carries a flag byte per group of three
// components: for the component with bit 7, 6 or 5 set, a value is read from the value stream, and bit 4, 3 or 2 (the
// same bit three lower) says the value is scaled by the component's scale; a value that is not scaled is an index, read
// from the index stream instead. A component with no bit set keeps its constant. Bits 1 and 0 say which of the next two
// flag bytes follow.
//
// The cache keeps four decoded frames (slots), each a run of channel records. ComputeInterpBits fills all four slots
// from the value and index streams; CacheFetch brings the asked frames into the least recently used slots, unpacking
// their records from the bit packed stream (DecompressFrameLo for 16 bit bases, inlined for 32 bit ones): per component
// a base, a bit width and that many bits of offset, the value (offset + base) * scale. When the cache's rotation flag
// is set, the first three components are a rotation's x, y and z and its w is rebuilt from them.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/bitstream/bitstream.h"
#include "lib/bitstream/bitstream_bits.h"
#include "math/math_keys.h"
#include "math/math_scalar_b4.h"

#pragma clang fp contract(off)

namespace detip::native::math {

namespace {

using bitstream::BitstreamCache;
using bitstream::BitstreamDecompressor;
using bitstream::BitstreamHeader;
using bitstream::LoadBig16;
using bitstream::LoadBig32;
using bitstream::ShiftLeftWord;
using bitstream::ShiftRightWord;

constexpr float kZero = 0.0f;  // 0x82000AC0
constexpr float kOne = 1.0f;   // 0x82000AB0

// The value stored to the same column of the four output slots.
void StoreToOutputs(float* const* outputs, uint32_t column, float value) {
  float* const out0 = outputs[0];
  float* const out1 = outputs[1];
  float* const out2 = outputs[2];
  float* const out3 = outputs[3];
  out0[column] = value;
  out1[column] = value;
  out2[column] = value;
  out3[column] = value;
}

// How many of the three components of a flag byte, from first, read an index: the component bit set and the bit three
// lower clear. A component at or past channels ends the count.
uint32_t CountIndexChannels(uint8_t flags, uint32_t first, uint32_t channels) {
  uint32_t count = 0;
  uint32_t channel = first;
  for (uint32_t mask = 0x80; mask != 0x10; mask >>= 1, ++channel) {
    if (!(channel < channels)) {
      break;
    }
    if ((flags & mask) != 0 && ((mask >> 3) & flags) == 0) {
      ++count;
    }
  }
  return count;
}

// An integer as the float the original's fcfid and frsp make of it.
float ToFloat(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// Where the packed records are read: the word the next value starts in and the bit in it (0 to 31).
struct BitCursor {
  const uint8_t* word;
  uint32_t bit;
};

BitCursor CursorAt(const uint8_t* address) {
  return {bitstream::WordOf(address), bitstream::BitOffsetOf(address)};
}

// width bits read at the cursor (its word and the next one), the cursor moved on by them.
uint32_t ReadBits(BitCursor& cursor, uint32_t width) {
  const uint32_t bit = cursor.bit;
  const uint32_t mask = ShiftLeftWord(1u, width) - 1u;
  const uint32_t bits = bitstream::ReadField(cursor.word, bit, mask);
  const uint32_t end = (width + bit) & 0xFFu;
  cursor.word += (end >> 3) & 0x1FFFFFFCu;
  cursor.bit = end & 0x1Fu;
  return bits;
}

// The rotation's w rebuilt from its x, y and z at xyz: the square root of 1 - (x x + y y + z z), or 0 when that is not
// above 0.
float RotationW(const float* xyz) {
  const float x = xyz[0];
  const float y = xyz[1];
  const float z = xyz[2];
  const float sum = x * x + y * y + z * z;
  const float rest = kOne - sum;
  if (!(rest > kZero)) {
    return kZero;
  }
  return mathSqrt(static_cast<double>(rest));
}

// One packed component group: the three components of a flag byte from first, into out (a float per component looked
// at, out moved on), stopping at the component count. A component with its flag bit reads a base, a bit width and that
// many bits of offset: its value is (offset + base) * its scale. With the bit three lower set too it only skips its
// base. The bases are 32 bit for a wide header (CacheFetch), else 16 bit (DecompressFrameLo).
template <bool kWide>
void UnpackGroup(const BitstreamHeader* header, BitstreamDecompressor* dec, uint8_t flags, uint32_t first, float*& out, BitCursor& bits) {
  constexpr uint32_t kBaseBytes = kWide ? 4 : 2;
  const uint8_t*& baseCursor = kWide ? dec->baseStream32 : dec->baseStream;
  uint32_t channel = first;
  for (uint32_t mask = 0x80; mask != 0x10; mask >>= 1, ++channel, ++out) {
    if (!(channel < header->inputstride)) {
      break;
    }
    if ((mask & flags) == 0) {
      continue;
    }
    if (((mask >> 3) & flags) != 0) {
      baseCursor += kBaseBytes;
      continue;
    }
    const int32_t base = kWide ? static_cast<int32_t>(LoadBig32(baseCursor)) : static_cast<int32_t>(LoadBig16(baseCursor));
    baseCursor += kBaseBytes;
    const uint32_t width = dec->numBitStream[0];
    ++dec->numBitStream;
    const uint32_t offset = ReadBits(bits, width);
    const float scale = header->shift[channel];
    *out = (ToFloat(offset) + ToFloat(base)) * scale;
  }
}

// The packed records of one frame unpacked into out: numChannels records, the cache's stride floats apart. Each record
// takes the header's components in runs of nine (a head flag byte and the ones its low bits call for, as in
// mathKeysCountIndices); the first run keeps a slot for the rotation's w after its first group (rebuilt there when the
// cache's rotation flag is 1) and one more after its second. The bits are read on from record to record.
//
// Retail quirk: in DecompressFrameLo (not wide), a run whose head byte calls for one more flag byte keeps that second
// slot whenever the decoder has a cache at all, not only when its rotation flag is set.
template <bool kWide>
void UnpackFrames(const BitstreamHeader* header, BitstreamDecompressor* dec, BitCursor bits, float* out) {
  const auto rotation = [dec] { return static_cast<int32_t>(dec->cacheheader->interpmode); };
  const auto keepsSecondSlot = [&] { return kWide ? rotation() != 0 : dec->cacheheader != nullptr; };
  if (dec->numChannels == 0) {
    return;
  }
  int32_t record = 0;
  do {
    float* at = out;
    for (int32_t first = 0; first < static_cast<int32_t>(header->inputstride); first += 9) {
      const uint32_t run = static_cast<uint32_t>(first);
      UnpackGroup<kWide>(header, dec, dec->channelStream[0], run, at, bits);
      if (first == 0) {
        const int32_t rotationFlag = rotation();
        if (rotationFlag != 0) {
          if (rotationFlag == 1) {
            *at = RotationW(out);
          }
          ++at;
        }
      }
      const uint8_t* const head = dec->channelStream;
      switch (head[0] & 3) {
        case 1:
          if (first == 0 && keepsSecondSlot()) {
            ++at;
          }
          dec->channelStream = head + 1;
          at += 3;
          UnpackGroup<kWide>(header, dec, head[1], run + 6, at, bits);
          break;
        case 2:
          dec->channelStream = head + 1;
          UnpackGroup<kWide>(header, dec, head[1], run + 3, at, bits);
          if (first == 0 && keepsSecondSlot()) {
            ++at;
          }
          at += 3;
          break;
        case 3:
          dec->channelStream = head + 1;
          UnpackGroup<kWide>(header, dec, head[1], run + 3, at, bits);
          if (first == 0 && rotation() != 0) {
            ++at;
          }
          ++dec->channelStream;
          UnpackGroup<kWide>(header, dec, dec->channelStream[0], run + 6, at, bits);
          break;
        default:
          if (first == 0 && rotation() != 0) {
            ++at;
          }
          at += 6;
          break;
      }
      ++dec->channelStream;
    }
    ++record;
    out += dec->cacheheader->numComponentsPerChannel;
  } while (record < static_cast<int32_t>(dec->numChannels));
}

// ComputeInterpBits' cursors, which mathKeysDecodeGroup moves on: the value and index streams, the index output and its
// nibble half, and the key counter.
struct DecodeCursors {
  const uint8_t* values;
  const uint8_t* indices;
  uint8_t* indexOut;
  uint8_t indexHalf;
  uint32_t keyCounter;
  float* outputs[4];
};

// The constants of the components of a flag byte the head byte does not call for, from first: each stored to column on
// of the four outputs (the key counter counting each), stopping at the component count.
void StoreConstants(const BitstreamHeader* header, DecodeCursors& c, uint32_t first, uint32_t column) {
  for (uint32_t channel = first; channel < first + 3 && channel < header->inputstride; ++channel, ++column) {
    ++c.keyCounter;
    StoreToOutputs(c.outputs, column, header->deflt[channel]);
  }
}

}  // namespace

// mathOptionsSetWord100(options, value): the decoder's frame cache (its word at +0x64; name proposed, the linker's).
void mathOptionsSetWord100(bitstream::BitstreamDecompressor* options, bitstream::BitstreamCache* value) {
  options->cacheheader = value;
}
DETIP_NATIVE(sub_8292BA40, mathOptionsSetWord100);

// mathKeysDecodeGroup(set, values, indices, index_out, decoder, flags, key, channel, column, outputs, index_half):
// decodes the three components of one flag byte, from channel, into column on of the four output slots, stopping at
// the component count. A scaled value is stored as value * scale; an index component copies its index plus one to the
// index output (a whole byte when values are wide, else the low or high nibble, as index_half says, which then flips),
// marks key *key in the decoder's bit array and stores 0; a component without a value stores its constant. key may be
// null; when it is not, it counts up once per component. The streams are moved on in place.
void mathKeysDecodeGroup(const bitstream::BitstreamHeader* set, const uint8_t** values, const uint8_t** indices, uint8_t** index_out, const bitstream::BitstreamCache* decoder, uint8_t flags, uint32_t* key, uint32_t channel, uint32_t column, float* const* outputs, uint8_t* index_half) {
  for (uint32_t mask = 0x80; mask != 0x10; mask >>= 1, ++channel) {
    if (!(channel < set->inputstride)) {
      break;
    }
    if ((flags & mask) == 0) {
      StoreToOutputs(outputs, column, set->deflt[channel]);
    } else {
      int32_t raw;
      if (set->hiPrecision != 0) {
        raw = static_cast<int32_t>(LoadBig32(*values));
        *values += 4;
      } else {
        raw = LoadBig16(*values);
        *values += 2;
      }
      if (((mask >> 3) & flags) != 0) {
        const float value = static_cast<float>(raw);
        StoreToOutputs(outputs, column, set->shift[channel] * value);
      } else {
        if (key != nullptr) {
          const uint32_t index = *key;
          uint32_t* const word = decoder->cachedInterpBits + ((index >> 5) & 0x07FFFFFFu);
          *word |= 1u << (index & 31);
        }
        const uint8_t* const source = *indices;
        if (set->hiPrecision != 0) {
          **index_out = static_cast<uint8_t>(source[0] + 1);
          ++*index_out;
          ++*indices;
        } else {
          // The shift is a byte times four, by srw: 32 or more gives 0.
          const uint32_t nibble = ShiftRightWord(source[0], (static_cast<uint32_t>(*index_half) << 2) & 0xFCu);
          **index_out = static_cast<uint8_t>((nibble & 0xFu) + 1);
          ++*index_out;
          *indices += *index_half;
          *index_half = *index_half == 0 ? 1 : 0;
        }
        StoreToOutputs(outputs, column, kZero);
      }
    }
    ++column;
    if (key != nullptr) {
      ++*key;
    }
  }
}
DETIP_NATIVE(sub_8292BA48, mathKeysDecodeGroup);

// mathKeysCountIndices(set): how many components of all channels read an index, over every flag byte of every channel.
// Each channel is a run of groups of nine components: a head flag byte for the first three, then the flag bytes its low
// two bits call for (1: components 6 to 8, 2: components 3 to 5, 3: both, 3 to 5 first).
uint32_t mathKeysCountIndices(const bitstream::BitstreamHeader* set) {
  uint32_t count = 0;
  const uint8_t* flagByte = set->channelStream;
  const uint32_t keyCount = set->numChannels;
  if (keyCount == 0) {
    return 0;
  }
  const uint32_t channels = set->inputstride;
  for (uint32_t key = keyCount; key != 0; --key) {
    if (channels == 0) {
      continue;
    }
    uint32_t third = 6;  // the first component of the group's third byte
    do {
      const uint8_t head = flagByte[0];
      count += CountIndexChannels(head, third - 6, channels);
      switch (head & 3) {
        case 1:
          ++flagByte;
          count += CountIndexChannels(flagByte[0], third, channels);
          break;
        case 2:
          ++flagByte;
          count += CountIndexChannels(flagByte[0], third - 3, channels);
          break;
        case 3:
          ++flagByte;
          count += CountIndexChannels(flagByte[0], third - 3, channels);
          ++flagByte;
          count += CountIndexChannels(flagByte[0], third, channels);
          break;
        default:
          break;
      }
      third += 9;
      ++flagByte;
    } while (third - 6 < channels);
  }
  return count;
}
DETIP_NATIVE(sub_8292BC18, mathKeysCountIndices);

// ComputeInterpBits(frames, cache, keyBytes, interpBitBytes, header): all four slots of the cache filled at once from the
// header's value and index streams (cleared first), frames records of them, the cache's stride floats apart. Each record
// takes the header's components in runs of nine through mathKeysDecodeGroup; the components of a flag byte the head
// byte does not call for take their constants. With the cache's rotation flag the first group (no key counted) is a
// rotation whose w is rebuilt after it, and the columns step past the rotation's slots. keyBytes and interpBitBytes are
// not read.
void ComputeInterpBits(uint32_t frames, bitstream::BitstreamCache* cache, [[maybe_unused]] uint32_t keyBytes, [[maybe_unused]] uint32_t interpBitBytes, const bitstream::BitstreamHeader* header) {
  constexpr int32_t kStepsEnd = -1;
  static constexpr int32_t kStepsPlain[] = {3, 3, 3, kStepsEnd};
  static constexpr int32_t kStepsRotation[] = {4, 4, 3, 0, 0, 0, kStepsEnd};
  const uint32_t size = cache->cacheLineSize;
  DecodeCursors c{};
  c.values = header->baseStream;
  c.indices = header->numBitStream;
  c.indexOut = cache->cachebitCount;
  c.indexHalf = 0;
  c.keyCounter = 0;
  const uint8_t* flagByte = header->channelStream;
  uint8_t* const first = reinterpret_cast<uint8_t*>(cache->cache.get());
  c.outputs[0] = reinterpret_cast<float*>(first);
  c.outputs[1] = reinterpret_cast<float*>(first + (size & ~3u));
  c.outputs[2] = reinterpret_cast<float*>(first + (std::rotl(size, 1) & ~3u));
  c.outputs[3] = reinterpret_cast<float*>(first + ((size * 3) & ~3u));
  for (float* output : c.outputs) {
    std::memset(output, 0, size);
  }
  const bool hasRotation = cache->interpmode != 0;
  const auto decode = [&](uint32_t* key, uint32_t channel, uint32_t column) {
    mathKeysDecodeGroup(header, &c.values, &c.indices, &c.indexOut, cache, flagByte[0], key, channel, column, c.outputs, &c.indexHalf);
  };
  for (uint32_t remaining = frames; remaining != 0;) {
    const int32_t* steps = nullptr;
    uint32_t column = 0;
    uint32_t channel = 0;
    const auto nextStep = [&steps] {
      return static_cast<uint32_t>(*steps++);
    };
    while (channel < header->inputstride) {
      if (steps == nullptr || *steps == kStepsEnd) {
        steps = hasRotation ? kStepsRotation : kStepsPlain;
      }
      if (channel == 0 && hasRotation) {
        decode(nullptr, 0, column);
        StoreToOutputs(c.outputs, column + 3, RotationW(c.outputs[0]));
      } else {
        decode(&c.keyCounter, channel, column);
      }
      const uint32_t head = flagByte[0] & 3;
      column += nextStep();
      switch (head) {
        case 0:
          StoreConstants(header, c, channel + 3, column);
          column += nextStep();
          StoreConstants(header, c, channel + 6, column);
          column += nextStep();
          break;
        case 1:
          StoreConstants(header, c, channel + 3, column);
          column += nextStep();
          ++flagByte;
          decode(&c.keyCounter, channel + 6, column);
          column += nextStep();
          break;
        case 2:
          ++flagByte;
          decode(&c.keyCounter, channel + 3, column);
          column += nextStep();
          StoreConstants(header, c, channel + 6, column);
          column += nextStep();
          break;
        default:
          ++flagByte;
          decode(&c.keyCounter, channel + 3, column);
          column += nextStep();
          ++flagByte;
          decode(&c.keyCounter, channel + 6, column);
          column += nextStep();
          break;
      }
      channel += 9;
      ++flagByte;
    }
    --remaining;
    for (float*& output : c.outputs) {
      output += cache->numComponentsPerChannel;
    }
  }
}
DETIP_NATIVE(sub_8292BE10, ComputeInterpBits);

// DecompressFrameLo(header, dec, bits, out): the packed records of one frame with 16 bit bases unpacked into out, from
// the bit address bits; with the cache's rotation flag 1 the vector version (DecompressJointFrameLoVMX) does it.
void DecompressFrameLo(const bitstream::BitstreamHeader* header, bitstream::BitstreamDecompressor* dec, const uint8_t* bits, float* out) {
  if (static_cast<int32_t>(dec->cacheheader->interpmode) == 1) {
    bitstream::DecompressJointFrameLoVMX(header, dec, bits, out, 0);
  } else {
    UnpackFrames<false>(header, dec, CursorAt(bits), out);
  }
}
DETIP_NATIVE(sub_8292C570, DecompressFrameLo);

// CacheFetch(header, dec, keys, mask): the frames (four words at keys) whose bit mask sets brought into the cache. Every
// slot ages by one and the asked frames already held are marked just used (age 4); each asked frame not held takes the
// oldest slot (the first of the oldest), whose frame is forgotten, the decoder's cursors are set to the header's
// streams and the frame's packed records are unpacked into the slot: 32 bit bases here, 16 bit ones through
// DecompressFrameLo. Nothing is unpacked without a value stream.
void CacheFetch(const bitstream::BitstreamHeader* header, bitstream::BitstreamDecompressor* dec, const uint32_t* keys, uint32_t mask) {
  constexpr uint8_t kJustUsed = 4;
  constexpr uint8_t kNoSlot = 255;
  BitstreamCache* const cache = dec->cacheheader;
  const uint8_t* const values = header->baseStream;
  for (uint8_t& age : cache->cachedLineAge) {
    if (age != 0) {
      age = static_cast<uint8_t>(age - 1);
    }
  }
  const uint32_t asked = mask & 0xFF;
  for (uint32_t i = 0; i < 4; ++i) {
    if ((ShiftLeftWord(1u, i) & asked) != 0) {
      const uint32_t slot = cache->cacheLocation[keys[i]];
      if (slot != kNoSlot) {
        // The slot byte is not checked against the four slots, as in the original (a slot past them lands in the
        // bytes after the ages).
        reinterpret_cast<uint8_t*>(cache->cachedLineAge)[slot] = kJustUsed;
      }
    }
  }
  for (uint32_t i = 0; i < 4; ++i) {
    if ((ShiftLeftWord(1u, i) & asked) == 0) {
      continue;
    }
    if (cache->cacheLocation[keys[i]] != kNoSlot) {
      continue;
    }
    const uint32_t key = keys[i];
    const uint8_t* const bitAddress = values + (static_cast<int32_t>(header->frameSize) * static_cast<int32_t>(key) + header->frameOffset + header->frameHeader);
    uint32_t oldest = 0;
    uint32_t oldestAge = kJustUsed;
    for (uint32_t slot = 0; slot < 4; ++slot) {
      if (cache->cachedLineAge[slot] < oldestAge) {
        oldestAge = cache->cachedLineAge[slot];
        oldest = slot;
      }
    }
    const int32_t forgotten = cache->cachedFrame[oldest];
    if (forgotten != -1) {
      cache->cacheLocation[static_cast<uint32_t>(forgotten)] = kNoSlot;
    }
    cache->cachedFrame[oldest] = static_cast<int32_t>(keys[i]);
    cache->cacheLocation[keys[i]] = static_cast<uint8_t>(oldest);
    cache->cachedLineAge[oldest] = kJustUsed;
    dec->channelStream = header->channelStream;
    dec->baseStream = header->baseStream;
    dec->baseStream32 = header->baseStream;
    dec->numBitStream = cache->cachebitCount;
    if (header->baseStream == nullptr) {
      continue;
    }
    float* const out = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(cache->cache.get()) + static_cast<int32_t>(oldest) * static_cast<int32_t>(cache->cacheLineSize));
    if (header->hiPrecision == 0) {
      DecompressFrameLo(header, dec, bitAddress, out);
    } else {
      UnpackFrames<true>(header, dec, CursorAt(bitAddress), out);
    }
  }
}
DETIP_NATIVE(sub_8292CC50, CacheFetch);

}  // namespace detip::native::math

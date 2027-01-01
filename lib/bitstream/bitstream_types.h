#pragma once

// bitstream, native: the structures of the R1Engine bitstream codec (stage 1 lib/bitstream, lib/bitstream/cache.cpp
// and math/math_keys.cpp, which reads the same three under other names) on host data.
//
// The header is the asset record a BITSTREAM or QUAT_BITSTREAM stream's timeVaryingData points to: its numbers are host
// order (the loader converts them), its streams point into the asset's own bytes, which stay as the asset has them and
// are read big endian (a base value is a big endian i16 or i32, a packed frame's bits come out of big endian words, the
// low bits first). The loader keeps the byte streams' blob 4 byte aligned, as the guest's was (a stream's bit offset is
// its address's low two bits), and leaves 16 readable bytes after it (the decoders read whole words and 16 byte windows
// past a stream's last bit).
//
// The decoder lives on its caller's stack for one decode and is never saved or shared, so it holds plain pointers and
// host function pointers; the cache lives in the animation's workspace (the native arena) and points into itself.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::bitstream {

// BitstreamHeader: a stream's asset record (the beta's names, with math_keys.cpp's in brackets).
struct BitstreamHeader {
  uint32_t unknown_00;                // +0x00
  Ptr<const float> shift;             // +0x04 a quantisation step per component [scales]; the VMX decoders' x, y and z
                                      //       scale vectors at 0, 3 and 6, the extra channel's at 9
  Ptr<const float> deflt;             // +0x08 the value of a component the stream leaves alone [constants]
  Ptr<const uint8_t> channelStream;   // +0x0C the flag bytes [flag_bytes]
  Ptr<const uint8_t> baseStream;      // +0x10 the base values, and the packed frames after them [values]
  Ptr<const uint8_t> numBitStream;    // +0x14 the bit counts [indices]
  uint16_t frameHeader;               // +0x18 [packed_offset]
  uint16_t frameOffset;               // +0x1A [packed_header]
  uint16_t frameSize;                 // +0x1C bytes of one frame's packed bits [packed_key_size]
  uint16_t inputstride;               // +0x1E components per channel (10 with an extra float channel) [channel_count]
  uint16_t numComponents;             // +0x20 floats per channel record in the cache
  uint16_t numChannels;               // +0x22 [key_count]
  uint16_t numFrames;                 // +0x24
  uint8_t hiPrecision;                // +0x26 32 bit base values and a whole bit count byte a component [wide_values]
  uint8_t unknown_27;                 // +0x27
};

// BitstreamCache: the decoded frames kept between decodes (bitstreamInitCache lays it out in the workspace, its lines
// kCacheHeaderBytes in) [mathKeyDecoder].
struct BitstreamCache {
  Ptr<float> cache;                   // +0x00 the four lines [outputs]
  uint32_t cacheLineSize;             // +0x04 bytes [slot_size]
  Ptr<uint8_t> cacheLocation;         // +0x08 a byte per frame (channel record set): its line, 255 for none [key_slots]
  int32_t cachedFrame[4];             // +0x0C the frame each line holds, -1 for none [slot_keys]
  uint8_t cachedLineAge[4];           // +0x1C 4 for the line used last, counting down [slot_ages]
  Ptr<uint32_t> cachedInterpBits;     // +0x20 a bit per key that read an index [used_keys]
  uint16_t numanimatedchannels;       // +0x24
  uint16_t numComponentsPerChannel;   // +0x26 [stride]
  Ptr<uint8_t> cachebitCount;         // +0x28 the index output, the packed frames' bit widths [index_bytes]
  uint32_t outputbuffersize;          // +0x2C
  uint32_t interpmode;                // +0x30 1 for quaternion records [rotation]
};

// The bytes of the workspace before the cache's lines.
inline constexpr uint32_t kCacheHeaderBytes = 0x80;
static_assert(sizeof(BitstreamCache) <= kCacheHeaderBytes);

// A component's dequantise function: from the four frames' decoded bits, the position between frames 1 and 2, the
// component's step and base value, its value into out0 (and, for some, out1).
using bitstreamDequantiseFunc = void (*)(const uint32_t* values, float position, float shift, float base, float* out0, float* out1);

// A channel's interpolation function: run after the channel's component is decoded into both buffers, it finishes the
// record (a rotation's w) and moves the output index on itself. Called with null buffers for a constant channel.
using bitstreamInterpFunc = void (*)(ml::mlQuat* outputBuffer, const ml::mlQuat* secondBuffer, float position, uint32_t flags, uint16_t* outputIdx);

// BitstreamMarker: each frame's stream (the word being read, null for a frame not decoded), the bits last decoded and
// the bit offset in the word.
struct BitstreamMarker {
  const uint8_t* stream[4];
  uint32_t value[4];
  uint8_t bitOffset[4];
};

// BitstreamDecompressor: one decode's settings and stream cursors [mathKeyBitstream].
struct BitstreamDecompressor {
  BitstreamMarker marker;
  const uint8_t* channelStream;              // [flag_cursor]
  const uint8_t* baseStream;                 // the next 16 bit base [base_cursor16]
  const uint8_t* baseStream32;               // the next 32 bit base [base_cursor32]
  const uint8_t* numBitStream;               // the next bit count [width_cursor]
  bitstreamDequantiseFunc singleInterpDeqFunc;
  const bitstreamDequantiseFunc* interpDeqFunc;  // a function per component, or null
  const bitstreamInterpFunc* interpFunc;          // a function per component, or null
  float interpPosition;
  uint8_t highLowMask;
  uint8_t highLowBit;                        // which nibble of the bit count byte is next
  uint8_t currentBit;
  uint8_t frameMask;                         // the four frames to decode, a bit each
  uint16_t numChannels;                      // [frame_count]
  uint16_t numInterpolatedChannels;
  uint32_t mode;                             // BitstreamInterpMode
  const uint8_t* channelMask;                // the LOD mask, a byte per channel
  const float* defaultOutput;
  const uint16_t* jointMap;                  // the channel each decoded channel feeds
  uint32_t numDefaultOutputs;
  uint32_t outputRecordSize;                 // floats
  BitstreamCache* cacheheader;               // [cache]
};

// BitstreamInterpMode.
inline constexpr uint32_t kModeCatmullRom = 1;

// The frame masks: frame 1 alone, frames 1 and 2, all four.
inline constexpr uint8_t kFramesOne = 2;
inline constexpr uint8_t kFramesTwo = 6;
inline constexpr uint8_t kFramesAll = 15;

// A joint record of the quaternion decoders: 12 floats, the rotation, a vector at +16 and four floats at +32.
inline constexpr uint32_t kJointFloats = 12;

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 lib/bitstream/cache.cpp, interpolate.cpp and math/math_keys.cpp).
static_assert(sizeof(BitstreamHeader) == 0x28 && offsetof(BitstreamHeader, inputstride) == 0x1E && offsetof(BitstreamHeader, hiPrecision) == 0x26);
static_assert(sizeof(BitstreamCache) == 0x34 && offsetof(BitstreamCache, cachedInterpBits) == 0x20 && offsetof(BitstreamCache, interpmode) == 0x30);
#endif

}  // namespace detip::native::bitstream

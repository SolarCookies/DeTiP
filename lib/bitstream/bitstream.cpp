// bitstream, native: the bitstream codec's decoder: its settings, the four frame streams it reads bits from, the entry
// that decodes a frame set (through the cache, the VMX Catmull-Rom path or the plain channel decoder), the animated
// info of a stream (which channels move), and the plain channel decoder (DecompressChannels, DecompressData).

#include <cstdint>

#include "core/native.h"
#include "lib/bitstream/bitstream.h"
#include "lib/bitstream/bitstream_bits.h"
#include "math/math_bits.h"
#include "math/math_keys.h"

#pragma clang fp contract(off)

namespace detip::native::bitstream {

namespace {

constexpr uint32_t kStreams = 4;

// The frame cache's global switch (0x82B94B4C), 1 in the data and never written.
constexpr bool kCacheEnabled = true;

// The animated info's flag bytes: per channel a group byte for each nine components: bits 5 to 7 the group's first
// three flags, bits 0 and 1 how many more bytes (each with three flags in bits 5 to 7) follow: 1 or 2 one, 3 two.
constexpr uint32_t kComponentsPerGroup = 9;
constexpr uint32_t kGroupFlags = 0xE0;
constexpr uint32_t kGroupMore = 3;

// A flag byte of the channel stream covers three components: bits 7 to 5 say a component is animated, bits 4 to 2
// that it has only its base value, and bits 1 and 0 how the next six go (kGroup...).
constexpr uint32_t kFirstChannelBit = 0x80;
constexpr uint32_t kPastLastChannelBit = 0x10;
constexpr uint32_t kBaseOnlyShift = 3;
constexpr uint32_t kGroupMask = 3;
constexpr uint32_t kGroupConstantSix = 0;        // the next six components are constant
constexpr uint32_t kGroupConstantThenFlags = 1;  // three constant components, then a flag byte for the three after them
constexpr uint32_t kGroupFlagsThenConstant = 2;  // a flag byte for the next three components, then three constant ones
constexpr uint32_t kGroupFlagsTwice = 3;         // a flag byte for each of the next two threes
constexpr int32_t kChannelsPerGroup = 9;
constexpr int32_t kChannelsPerFlags = 3;

// The channel decoder's second output buffer (128 floats in the guest's frame).
constexpr uint32_t kSecondBufferFloats = 128;

// The next base value: a 32 bit one for a high precision header, else a 16 bit one, both signed.
float NextBase(BitstreamDecompressor* dec, bool hiPrecision) {
  int32_t value;
  if (hiPrecision) {
    value = static_cast<int32_t>(LoadBig32(dec->baseStream32));
    dec->baseStream32 += 4;
  } else {
    value = LoadBig16(dec->baseStream);
    dec->baseStream += 2;
  }
  return static_cast<float>(static_cast<double>(value));
}

// The bits of the next component: a whole byte plus one for a high precision header, else the next nibble plus one (the
// low nibble first, highLowBit saying which; the stream moves on after the high one).
uint8_t NextBitCount(BitstreamDecompressor* dec, bool hiPrecision) {
  const uint8_t* const stream = dec->numBitStream;
  if (hiPrecision) {
    dec->numBitStream = stream + 1;
    return static_cast<uint8_t>(stream[0] + 1);
  }
  const uint32_t highLow = dec->highLowBit;
  const uint32_t packed = stream[0];
  dec->numBitStream = stream + highLow;
  const uint32_t nibble = ShiftRightWord(packed, (highLow << 2) & 0xFC) & 0xF;
  dec->highLowBit = highLow == 0 ? 1 : 0;
  return static_cast<uint8_t>(nibble + 1);
}

// An animated component's value: the decoder's dequantise function for the component (or its single one) given the
// decoded bits, the position, the step and the base value writes the outputs; without one the first frame's bits added
// to the base value, times the step, go into both.
void Dequantise(BitstreamDecompressor* dec, uint32_t channel, float shift, float baseValue, float* output0, float* output1) {
  bitstreamDequantiseFunc dequantise = dec->interpDeqFunc != nullptr ? dec->interpDeqFunc[channel] : nullptr;
  if (dequantise == nullptr) {
    dequantise = dec->singleInterpDeqFunc;
  }
  if (dequantise != nullptr) {
    dequantise(dec->marker.value, dec->interpPosition, shift, baseValue, output0, output1);
    return;
  }
  const float sum = static_cast<float>(static_cast<double>(static_cast<int64_t>(dec->marker.value[1]))) + baseValue;
  *output0 = sum * shift;
  *output1 = sum * shift;
}

// When interpolating, the component's interpolation function (if the decoder has one for it) called with both buffers,
// the position, the flag byte and the output index, which it moves on itself. Returns whether it ran.
bool RunInterpolation(const BitstreamDecompressor* dec, uint32_t interp, uint32_t channel, float* outputBuffer, float* secondBuffer, uint32_t flags, uint16_t* outputIdx) {
  if (interp == 0 || dec->interpFunc == nullptr) {
    return false;
  }
  const bitstreamInterpFunc function = dec->interpFunc[channel];
  if (function == nullptr) {
    return false;
  }
  function(reinterpret_cast<ml::mlQuat*>(outputBuffer), reinterpret_cast<const ml::mlQuat*>(secondBuffer), dec->interpPosition, flags, outputIdx);
  return true;
}

// The channel decoder's indices, the output index and the input index (its frame's +80 and +82).
struct ChannelIndices {
  uint16_t output;
  uint16_t input;
};

// The constant components from first up to end (and the header's inputstride) after a flag byte's: each takes its
// default into the buffer at the output index. With interpolate the interpolation function of the input index's
// component moves the output index (called with no buffers and position 0), or it moves on by one; without, both
// indices move on by one.
void ConstantChannels(const BitstreamHeader* header, const BitstreamDecompressor* dec, float* buffer, ChannelIndices& indices, int32_t first, int32_t end, bool interpolate) {
  uint32_t inputIndex = indices.input;
  for (int32_t channel = first; channel < static_cast<int32_t>(header->inputstride) && channel < end; ++channel) {
    buffer[indices.output] = header->deflt[channel];
    if (!interpolate) {
      ++indices.input;
      ++indices.output;
      continue;
    }
    const bitstreamInterpFunc function = dec->interpFunc != nullptr ? dec->interpFunc[inputIndex] : nullptr;
    if (function != nullptr) {
      function(nullptr, nullptr, 0.0f, 0, &indices.output);
    } else {
      ++indices.output;
    }
    inputIndex = (inputIndex + 1) & 0xFFFF;
    indices.input = static_cast<uint16_t>(inputIndex);
  }
}

}  // namespace

// bitstreamInit(dec): a decoder with no streams, one channel, every interpolated channel, frame 1 alone, at position 0.
// The marker and baseStream32 keep what the caller's memory held, as in the original.
void bitstreamInit(BitstreamDecompressor* dec) {
  dec->channelStream = nullptr;
  dec->baseStream = nullptr;
  dec->interpPosition = 0.0f;
  dec->numBitStream = nullptr;
  dec->singleInterpDeqFunc = nullptr;
  dec->interpDeqFunc = nullptr;
  dec->interpFunc = nullptr;
  dec->numChannels = 1;
  dec->numInterpolatedChannels = 0xFFFF;
  dec->highLowMask = 15;
  dec->highLowBit = 0;
  dec->currentBit = 0;
  dec->outputRecordSize = 0;
  dec->frameMask = kFramesOne;
  dec->mode = 0;
  dec->channelMask = nullptr;
  dec->defaultOutput = nullptr;
  dec->numDefaultOutputs = 0;
  dec->cacheheader = nullptr;
  dec->jointMap = nullptr;
}
DETIP_NATIVE(sub_8292D508, bitstreamInit);

// bitstreamSetJointMap(dec, jointMap): the channel each decoded channel feeds.
void bitstreamSetJointMap(BitstreamDecompressor* dec, const uint16_t* jointMap) {
  dec->jointMap = jointMap;
}
DETIP_NATIVE(sub_8292D578, bitstreamSetJointMap);

// bitstreamSetNumChannels(dec, numChannels): the channels to decode.
void bitstreamSetNumChannels(BitstreamDecompressor* dec, uint16_t numChannels) {
  dec->numChannels = numChannels;
}
DETIP_NATIVE(sub_8292D580, bitstreamSetNumChannels);

// bitstreamSetOutputRecordSize(dec, size): the floats per output record.
void bitstreamSetOutputRecordSize(BitstreamDecompressor* dec, uint16_t size) {
  dec->outputRecordSize = size;
}
DETIP_NATIVE(sub_8292D588, bitstreamSetOutputRecordSize);

// bitstreamSetNumInterpolatedChannels(dec, count): the channels that are interpolated.
void bitstreamSetNumInterpolatedChannels(BitstreamDecompressor* dec, uint16_t count) {
  dec->numInterpolatedChannels = count;
}
DETIP_NATIVE(sub_8292D598, bitstreamSetNumInterpolatedChannels);

// bitstreamSetFrameMask(dec, mask): which of the four frames are decoded.
void bitstreamSetFrameMask(BitstreamDecompressor* dec, uint8_t mask) {
  dec->frameMask = mask;
}
DETIP_NATIVE(sub_8292D5A0, bitstreamSetFrameMask);

// bitstreamSetChannelMask(dec, mask): the LOD mask of the channels to decode.
void bitstreamSetChannelMask(BitstreamDecompressor* dec, const uint8_t* mask) {
  dec->channelMask = mask;
}
DETIP_NATIVE(sub_8292D5A8, bitstreamSetChannelMask);

// bitstreamSetDefaultOutput(dec, outputs): the values of channels the stream does not decode.
void bitstreamSetDefaultOutput(BitstreamDecompressor* dec, const float* outputs) {
  dec->defaultOutput = outputs;
}
DETIP_NATIVE(sub_8292D5B0, bitstreamSetDefaultOutput);

// bitstreamSetNumDefaultOutputs(dec, count): the default values.
void bitstreamSetNumDefaultOutputs(BitstreamDecompressor* dec, uint32_t count) {
  dec->numDefaultOutputs = count;
}
DETIP_NATIVE(sub_8292D5B8, bitstreamSetNumDefaultOutputs);

// bitstreamSetInterpPosition(dec, position): the position between frames to decode at.
void bitstreamSetInterpPosition(BitstreamDecompressor* dec, float position) {
  dec->interpPosition = position;
}
DETIP_NATIVE(sub_8292D5C0, bitstreamSetInterpPosition);

void animDecoderSetMode(BitstreamDecompressor* dec, uint32_t mode) {
  dec->mode = mode;
}

void animDecoderSetInterpDeqFunc(BitstreamDecompressor* dec, const bitstreamDequantiseFunc* table) {
  dec->interpDeqFunc = table;
}

void animDecoderSetInterpFunc(BitstreamDecompressor* dec, const bitstreamInterpFunc* table) {
  dec->interpFunc = table;
}

void animDecoderSetSingleInterpDeqFunc(BitstreamDecompressor* dec, bitstreamDequantiseFunc func) {
  dec->singleInterpDeqFunc = func;
}

// DecodeBitstream(dec, numBits, skip): reads numBits from each frame's stream: unless skip is set, each frame in the
// frame mask has them (read across its word and the next, from the bit offset) in its value; every stream moves on by
// numBits (at most 28 bytes at a time, as the original masks it).
void DecodeBitstream(BitstreamDecompressor* dec, uint8_t numBits, uint32_t skip) {
  BitstreamMarker& marker = dec->marker;
  for (uint32_t frame = 0; frame < kStreams; ++frame) {
    if (marker.stream[frame] == nullptr) {
      continue;
    }
    if (skip == 0 && (dec->frameMask & ShiftLeftWord(1, frame)) != 0) {
      marker.value[frame] = ReadField(marker.stream[frame], marker.bitOffset[frame], ShiftLeftWord(1, numBits) - 1);
    }
    const uint32_t offset = (marker.bitOffset[frame] + static_cast<uint32_t>(numBits)) & 0xFF;
    marker.bitOffset[frame] = static_cast<uint8_t>(offset & 0x1F);
    marker.stream[frame] += (offset >> 3) & 0x1C;
  }
}
DETIP_NATIVE(sub_8292D848, DecodeBitstream);

// SetStreams(dec, header, frames, frameMask): points each frame's stream at its frame's data (word aligned, the rest of
// the address as the bit offset), or clears the frames outside frameMask.
void SetStreams(BitstreamDecompressor* dec, const BitstreamHeader* header, const uint32_t* frames, uint8_t frameMask) {
  const uint8_t* const data = header->baseStream;
  const uint8_t* start[kStreams];
  for (uint32_t frame = 0; frame < kStreams; ++frame) {
    if ((ShiftLeftWord(1, frame) & frameMask) != 0) {
      start[frame] = data + (frames[frame] * header->frameSize + header->frameOffset + header->frameHeader);
    } else {
      start[frame] = nullptr;
    }
  }
  BitstreamMarker& marker = dec->marker;
  for (uint32_t frame = 0; frame < kStreams; ++frame) {
    if (start[frame] != nullptr) {
      marker.stream[frame] = WordOf(start[frame]);
      marker.bitOffset[frame] = static_cast<uint8_t>(BitOffsetOf(start[frame]));
    } else {
      marker.stream[frame] = nullptr;
      marker.bitOffset[frame] = 0;
    }
  }
}
DETIP_NATIVE(sub_8292D908, SetStreams);

// bitstreamDecompress(dec, header, outputBuffer, frames): decodes the frames into outputBuffer: through the frame cache
// when the decoder has one, the cache is on and there is no joint map; else by the VMX Catmull-Rom decoder when it
// applies (16 bit bases, Catmull-Rom, all four frames, no joint map, with base and bit streams); else channel by
// channel.
void bitstreamDecompress(BitstreamDecompressor* dec, const BitstreamHeader* header, float* outputBuffer, const uint32_t* frames) {
  if (dec->cacheheader != nullptr && kCacheEnabled && dec->jointMap == nullptr) {
    math::CacheFetch(header, dec, frames, dec->frameMask);
    Interpolate(dec, frames, outputBuffer);
    return;
  }
  dec->highLowBit = 0;
  dec->channelStream = header->channelStream;
  dec->baseStream = header->baseStream;
  dec->baseStream32 = header->baseStream;
  dec->numBitStream = header->numBitStream;
  if (header->hiPrecision == 0 && dec->mode == kModeCatmullRom && dec->frameMask == kFramesAll && dec->jointMap == nullptr && dec->baseStream != nullptr && dec->numBitStream != nullptr) {
    DecompressChannelsCatmullRomVMX(header, frames, outputBuffer, dec);
    return;
  }
  SetStreams(dec, header, frames, dec->frameMask);
  DecompressChannels(header, outputBuffer, dec);
}
DETIP_NATIVE(sub_8292E098, bitstreamDecompress);

// bitstreamDecompressAnimatedInfo(dec, header, buffer, bitPerChannel): which channels the stream animates, from the
// group bytes of the channel stream (inputstride components a channel, in groups of nine). With bitPerChannel, one bit
// a channel (in the joint map's order when the decoder has one) is set when any of its flags is, or cleared without a
// joint map. Without it, every channel's flags are packed into buffer, three bits a group byte, most significant first.
void bitstreamDecompressAnimatedInfo(BitstreamDecompressor* dec, const BitstreamHeader* header, uint8_t* buffer, uint32_t bitPerChannel) {
  const uint8_t* stream = header->channelStream;
  if (bitPerChannel != 0) {
    uint32_t mapIndex = 0;
    for (int32_t channel = 0; channel < static_cast<int32_t>(dec->numChannels); ++channel) {
      const uint16_t* const jointMap = dec->jointMap;
      uint32_t animated = 0;
      bool counted = jointMap == nullptr || static_cast<int32_t>(jointMap[mapIndex]) == channel;
      if (counted) {
        const uint32_t components = header->inputstride;
        ++mapIndex;
        counted = static_cast<int32_t>(components) > 0;
        if (counted) {
          for (uint32_t group = (components - 1) / kComponentsPerGroup + 1; group != 0; --group) {
            const uint32_t first = *stream++;
            const int32_t more = static_cast<int32_t>(first & kGroupMore);
            animated |= (first & kGroupFlags) != 0 ? 1u : 0u;
            if (more <= 0) {
              continue;
            }
            if (more <= 2) {
              animated |= (*stream++ & kGroupFlags) != 0 ? 1u : 0u;
            } else if (more == 3) {
              const uint32_t second = stream[0];
              const uint32_t third = stream[1];
              animated |= (second & kGroupFlags) != 0 ? 1u : 0u;
              stream += 2;
              animated |= (third & kGroupFlags) != 0 ? 1u : 0u;
            }
          }
        }
      }
      if (counted && animated != 0) {
        math::mathBitSet(buffer, static_cast<uint32_t>(channel));
      } else if (jointMap == nullptr) {
        math::mathBitClear(buffer, static_cast<uint32_t>(channel));
      }
    }
    return;
  }
  // Every channel's flags packed, most significant first: pending bits wait in the top of bits.
  uint32_t bits = 0;
  int32_t pending = 0;
  if (dec->numChannels == 0) {
    return;
  }
  for (int32_t channel = 0; channel < static_cast<int32_t>(dec->numChannels); ++channel) {
    int32_t left = static_cast<int32_t>(header->inputstride);
    if (left <= 0) {
      continue;
    }
    for (int32_t component = 0; component < static_cast<int32_t>(header->inputstride); component += kComponentsPerGroup) {
      const uint32_t first = *stream++;
      bits |= ShiftLeftWord(first & kGroupFlags, static_cast<uint32_t>(24 - pending));
      const uint32_t more = first & kGroupMore;
      pending += 3;
      if (more == 1 || more == 2) {
        const uint32_t shift = static_cast<uint32_t>((more == 1 ? 21 : 24) - pending);
        bits |= ShiftLeftWord(*stream++ & kGroupFlags, shift);
      } else if (more == 3) {
        const uint32_t second = stream[0];
        const uint32_t third = stream[1];
        bits |= ShiftLeftWord(second & kGroupFlags, static_cast<uint32_t>(24 - pending));
        bits |= ShiftLeftWord(third & kGroupFlags, static_cast<uint32_t>(21 - pending));
        stream += 2;
      }
      pending += 6;
      if (pending > left) {
        pending = left;
      }
      if (pending >= 8) {
        const uint32_t whole = static_cast<uint32_t>(pending) & ~7u;
        uint32_t bytes = static_cast<uint32_t>(pending) >> 3;
        pending -= static_cast<int32_t>(whole);
        left -= static_cast<int32_t>(whole);
        do {
          *buffer++ = static_cast<uint8_t>(bits >> 24);
          bits <<= 8;
        } while (--bytes != 0);
      }
    }
  }
  if (pending != 0) {
    *buffer = static_cast<uint8_t>(bits >> 24);
  }
}
DETIP_NATIVE(sub_8292D5C8, bitstreamDecompressAnimatedInfo);

// DecompressData(header, dec, outputBuffer, secondBuffer, outputIdx, inputIdx, interp, incOnly): the three components of
// the flag byte at the channel stream, from *inputIdx on (up to the header's inputstride), into both buffers at
// *outputIdx. A constant component takes its default, a base only one its base value times its step; an animated one
// reads its bits (DecodeBitstream) and is dequantised. With interp a component's interpolation function may then move
// the output index itself; otherwise it moves on by one. With incOnly an animated component's bits are skipped and
// nothing is dequantised or interpolated.
void DecompressData(const BitstreamHeader* header, BitstreamDecompressor* dec, float* outputBuffer, float* secondBuffer, uint16_t* outputIdx, uint16_t* inputIdx, uint32_t interp, uint32_t incOnly) {
  uint16_t output = *outputIdx;
  uint32_t channel = *inputIdx;
  const uint32_t flags = dec->channelStream[0];
  const bool hiPrecision = header->hiPrecision != 0;
  for (uint32_t bit = kFirstChannelBit; bit != kPastLastChannelBit; bit >>= 1, channel = (channel + 1) & 0xFFFF) {
    if (channel >= header->inputstride) {
      break;
    }
    const float shift = header->shift[channel];
    if ((flags & bit) == 0) {
      outputBuffer[output] = header->deflt[channel];
      secondBuffer[output] = header->deflt[channel];
    } else if (((bit >> kBaseOnlyShift) & flags) != 0) {
      const float value = NextBase(dec, hiPrecision) * shift;
      outputBuffer[output] = value;
      secondBuffer[output] = value;
    } else {
      const float baseValue = NextBase(dec, hiPrecision);
      const uint8_t numBits = NextBitCount(dec, hiPrecision);
      DecodeBitstream(dec, numBits, incOnly);
      if (incOnly == 0) {
        Dequantise(dec, channel, shift, baseValue, &outputBuffer[output], &secondBuffer[output]);
      }
    }
    if (incOnly == 0 && RunInterpolation(dec, interp, channel, outputBuffer, secondBuffer, flags, &output)) {
      continue;
    }
    ++output;
  }
  *outputIdx = output;
  *inputIdx = static_cast<uint16_t>(channel);
}
DETIP_NATIVE(sub_8292D9C8, DecompressData);

// DecompressChannels(header, buffer, dec): every record (a joint) the decoder takes into its output record in buffer. A
// record the joint map leaves out is skipped. Its components come in groups of nine: the flag byte of the first three
// (DecompressData), then by its low two bits more flag bytes or constant components for the other six. A record outside
// the channel mask is only read past, its outputs the decoder's defaults. Records are outputRecordSize floats apart, or
// as many as were written.
void DecompressChannels(const BitstreamHeader* header, float* buffer, BitstreamDecompressor* dec) {
  float secondBuffer[kSecondBufferFloats];
  ChannelIndices indices{0, 0};
  uint32_t mapIndex = 0;
  for (int32_t record = 0; record < static_cast<int32_t>(dec->numChannels); ++record) {
    const uint16_t* const jointMap = dec->jointMap;
    if (jointMap != nullptr && static_cast<int32_t>(jointMap[mapIndex]) != record) {
      buffer += dec->outputRecordSize;
      continue;
    }
    ++mapIndex;
    const uint32_t incOnly = dec->channelMask != nullptr && dec->channelMask[record] == 0 ? 1u : 0u;
    const uint32_t numInterpolated = dec->numInterpolatedChannels;
    const uint32_t interp = numInterpolated == 0xFFFF || record < static_cast<int32_t>(numInterpolated) ? 1u : 0u;
    const auto decodeFlags = [&] {
      DecompressData(header, dec, buffer, secondBuffer, &indices.output, &indices.input, interp, incOnly);
    };
    // next is the first component after the group's first three.
    for (int32_t next = kChannelsPerFlags; next - kChannelsPerFlags < static_cast<int32_t>(header->inputstride); next += kChannelsPerGroup) {
      decodeFlags();
      const uint32_t group = dec->channelStream[0] & kGroupMask;
      if (group == kGroupConstantSix) {
        if (incOnly == 0) {
          ConstantChannels(header, dec, buffer, indices, next, next + 2 * kChannelsPerFlags, true);
        }
      } else if (group == kGroupConstantThenFlags) {
        if (incOnly == 0) {
          ConstantChannels(header, dec, buffer, indices, next, next + kChannelsPerFlags, true);
        }
        ++dec->channelStream;
        decodeFlags();
      } else if (group == kGroupFlagsThenConstant) {
        ++dec->channelStream;
        decodeFlags();
        if (incOnly == 0) {
          ConstantChannels(header, dec, buffer, indices, next + kChannelsPerFlags, next + 2 * kChannelsPerFlags, false);
        }
      } else if (group == kGroupFlagsTwice) {
        ++dec->channelStream;
        decodeFlags();
        ++dec->channelStream;
        decodeFlags();
      }
      ++dec->channelStream;
    }
    uint32_t recordFloats;
    if (incOnly != 0) {
      for (int32_t i = 0; i < static_cast<int32_t>(dec->numDefaultOutputs); ++i) {
        buffer[i] = dec->defaultOutput[i];
      }
      recordFloats = dec->outputRecordSize != 0 ? dec->outputRecordSize : dec->numDefaultOutputs;
    } else {
      recordFloats = dec->outputRecordSize != 0 ? dec->outputRecordSize : indices.output;
    }
    indices = {0, 0};
    buffer += recordFloats;
  }
}
DETIP_NATIVE(sub_8292DC80, DecompressChannels);

}  // namespace detip::native::bitstream
